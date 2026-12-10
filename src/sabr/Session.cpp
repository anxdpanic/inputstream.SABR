/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "Session.h"

#include "ump/PartType.h"

#include <algorithm>

namespace sabr
{

namespace
{
constexpr size_t READ_CHUNK = 64 * 1024;
constexpr int32_t DEFAULT_READAHEAD_MS = 30000;
constexpr int32_t ATTESTATION_REQUIRED = 3;
// What YouTube's own players add to a SABR address, besides the request number.
constexpr const char* URL_FLAGS = "&ump=1&srfvp=1&alr=yes";
} // namespace

Session::Session(SessionConfig config, net::Transport& transport)
  : m_config(std::move(config)),
    m_transport(transport),
    m_url(m_config.url),
    m_audio(m_config.audioFormat),
    m_video(m_config.videoFormat)
{
}

FetchResult Session::Fetch(SegmentSink& sink)
{
  m_backoffMs = 0;
  m_pending.clear();
  const std::vector<uint8_t> body = EncodeAbrRequest(BuildRequest());
  std::unique_ptr<net::ResponseStream> reply = m_transport.Post(RequestUrl(), body);
  if (!reply)
  {
    Fail("the SABR request failed");
    return FetchResult::RETRY;
  }
  return ReadReply(*reply, sink);
}

void Session::Seek(int64_t timeMs)
{
  m_audio.ClearBuffered();
  m_video.ClearBuffered();
  m_playerTimeMs = timeMs;
}

bool Session::Finished() const
{
  return m_audio.Finished() && m_video.Finished();
}

int64_t Session::BufferedEndMs() const
{
  if (Finished())
    return DurationMs();
  if (!m_audio.HasBuffered() || !m_video.HasBuffered())
    return 0;
  return std::min(m_audio.Finished() ? INT64_MAX : m_audio.BufferedEndMs(),
                  m_video.Finished() ? INT64_MAX : m_video.BufferedEndMs());
}

int64_t Session::DurationMs() const
{
  return std::max(m_audio.HasMetadata() ? m_audio.EndTimeMs() : 0,
                  m_video.HasMetadata() ? m_video.EndTimeMs() : 0);
}

int32_t Session::TargetReadaheadMs() const
{
  const int32_t target = std::max(m_policy.targetAudioReadaheadMs, m_policy.targetVideoReadaheadMs);
  return target > 0 ? target : DEFAULT_READAHEAD_MS;
}

AbrRequest Session::BuildRequest() const
{
  AbrRequest request;
  request.playerTimeMs = m_playerTimeMs;
  request.ustreamerConfig = m_config.ustreamerConfig;
  request.initializedFormats = InitializedFormats();
  request.bufferedRanges = BufferedRanges();
  request.audioFormats = {m_config.audioFormat};
  request.videoFormats = {m_config.videoFormat};
  request.client = m_config.client;
  request.poToken = m_config.poToken;
  request.playbackCookie = m_playbackCookie;
  request.contexts = m_contexts.ToSend();
  request.unsentContextTypes = m_contexts.Unsent();
  return request;
}

std::vector<BufferedRange> Session::BufferedRanges() const
{
  std::vector<BufferedRange> ranges;
  for (const FormatState* format : {&m_audio, &m_video})
  {
    if (format->HasBuffered())
      ranges.push_back(format->Buffered());
  }
  return ranges;
}

std::vector<FormatId> Session::InitializedFormats() const
{
  std::vector<FormatId> formats;
  for (const FormatState* format : {&m_audio, &m_video})
  {
    if (format->Initialized())
      formats.push_back(format->Id());
  }
  return formats;
}

std::string Session::RequestUrl()
{
  return m_url + "&rn=" + std::to_string(++m_requestNumber) + URL_FLAGS;
}

FetchResult Session::ReadReply(net::ResponseStream& reply, SegmentSink& sink)
{
  ump::PartParser parser;
  std::vector<uint8_t> chunk(READ_CHUNK);
  ump::Part part;
  int read;
  while ((read = reply.Read(chunk.data(), chunk.size())) > 0)
  {
    parser.Feed(chunk.data(), static_cast<size_t>(read));
    while (parser.Next(part))
    {
      if (!HandlePart(part, sink))
        return FetchResult::FATAL;
    }
  }
  if (read < 0 || parser.Pending() > 0)
  {
    Fail("the SABR reply was cut short");
    return FetchResult::RETRY;
  }
  return FetchResult::OK;
}

bool Session::HandlePart(const ump::Part& part, SegmentSink& sink)
{
  switch (part.type)
  {
    case ump::PART_MEDIA_HEADER:
      return OnMediaHeader(part.payload);
    case ump::PART_MEDIA:
      return OnMedia(part.payload);
    case ump::PART_MEDIA_END:
      return OnMediaEnd(part.payload, sink);
    case ump::PART_FORMAT_INITIALIZATION_METADATA:
      return OnFormatInitializationMetadata(part.payload);
    case ump::PART_NEXT_REQUEST_POLICY:
      return OnNextRequestPolicy(part.payload);
    case ump::PART_SABR_REDIRECT:
      return OnSabrRedirect(part.payload);
    case ump::PART_SABR_ERROR:
      return OnSabrError(part.payload);
    case ump::PART_SABR_SEEK:
      return OnSabrSeek(part.payload);
    case ump::PART_RELOAD_PLAYER_RESPONSE:
      return Fail("YouTube asked for a new player response");
    case ump::PART_STREAM_PROTECTION_STATUS:
      return OnStreamProtectionStatus(part.payload);
    case ump::PART_SABR_CONTEXT_UPDATE:
      return OnSabrContextUpdate(part.payload);
    case ump::PART_SABR_CONTEXT_SENDING_POLICY:
      return OnSabrContextSendingPolicy(part.payload);
    default:
      return true;
  }
}

bool Session::OnMediaHeader(const std::vector<uint8_t>& payload)
{
  MediaHeader header;
  if (!DecodeMediaHeader(payload, header))
    return Fail("a SABR media header was malformed");
  if (header.compression != 0)
    return Fail("compressed SABR segments aren't supported");
  m_pending[header.headerId] = PendingSegment{header, {}};
  return true;
}

bool Session::OnMedia(const std::vector<uint8_t>& payload)
{
  MediaChunk chunk;
  if (!DecodeMediaChunk(payload, chunk))
    return Fail("a SABR media part was malformed");
  const auto pending = m_pending.find(chunk.headerId);
  if (pending != m_pending.end())
    pending->second.data.insert(pending->second.data.end(), payload.begin() + chunk.dataOffset,
                                payload.end());
  return true;
}

bool Session::OnMediaEnd(const std::vector<uint8_t>& payload, SegmentSink& sink)
{
  MediaChunk chunk;
  if (!DecodeMediaChunk(payload, chunk))
    return Fail("a SABR media end was malformed");
  const auto pending = m_pending.find(chunk.headerId);
  if (pending == m_pending.end())
    return true;
  Deliver(pending->second, sink);
  m_pending.erase(pending);
  return true;
}

void Session::Deliver(const PendingSegment& segment, SegmentSink& sink)
{
  const MediaHeader& header = segment.header;
  FormatState* format = FindFormat(header.formatId.itag ? header.formatId.itag : header.itag);
  if (!format)
    return;
  if (header.isInitSegment)
  {
    if (!format->Initialized())
    {
      format->MarkInitialized();
      sink.OnInitSegment(format->Id(), segment.data);
    }
    return;
  }
  if (format->AddSegment(header))
    sink.OnMediaSegment(format->Id(), header, segment.data);
}

bool Session::OnFormatInitializationMetadata(const std::vector<uint8_t>& payload)
{
  FormatInitializationMetadata metadata;
  if (!DecodeFormatInitializationMetadata(payload, metadata))
    return Fail("SABR format metadata was malformed");
  if (FormatState* format = FindFormat(metadata.formatId.itag))
    format->SetMetadata(metadata);
  return true;
}

bool Session::OnNextRequestPolicy(const std::vector<uint8_t>& payload)
{
  NextRequestPolicy policy;
  if (!DecodeNextRequestPolicy(payload, policy))
    return Fail("a SABR request policy was malformed");
  m_policy = policy;
  m_backoffMs = policy.backoffTimeMs;
  if (!policy.playbackCookie.empty())
    m_playbackCookie = policy.playbackCookie;
  return true;
}

bool Session::OnSabrRedirect(const std::vector<uint8_t>& payload)
{
  SabrRedirect redirect;
  if (!DecodeSabrRedirect(payload, redirect) || redirect.url.empty())
    return Fail("a SABR redirect was malformed");
  m_url = redirect.url;
  return true;
}

bool Session::OnSabrError(const std::vector<uint8_t>& payload)
{
  SabrError error;
  DecodeSabrError(payload, error);
  return Fail("YouTube refused the SABR request: " + error.type + " (" +
              std::to_string(error.code) + ")");
}

bool Session::OnSabrSeek(const std::vector<uint8_t>& payload)
{
  SabrSeek seek;
  if (!DecodeSabrSeek(payload, seek))
    return Fail("a SABR seek was malformed");
  Seek(seek.TimeMs());
  return true;
}

bool Session::OnStreamProtectionStatus(const std::vector<uint8_t>& payload)
{
  StreamProtectionStatus status;
  if (!DecodeStreamProtectionStatus(payload, status))
    return Fail("a SABR protection status was malformed");
  if (status.status == ATTESTATION_REQUIRED)
    return Fail("YouTube wants a PO token for this stream");
  return true;
}

bool Session::OnSabrContextUpdate(const std::vector<uint8_t>& payload)
{
  SabrContextUpdate update;
  if (!DecodeSabrContextUpdate(payload, update))
    return Fail("a SABR context update was malformed");
  m_contexts.Update(update);
  return true;
}

bool Session::OnSabrContextSendingPolicy(const std::vector<uint8_t>& payload)
{
  SabrContextSendingPolicy policy;
  if (!DecodeSabrContextSendingPolicy(payload, policy))
    return Fail("a SABR context policy was malformed");
  m_contexts.ApplyPolicy(policy);
  return true;
}

FormatState* Session::FindFormat(int32_t itag)
{
  if (m_audio.Matches(itag))
    return &m_audio;
  if (m_video.Matches(itag))
    return &m_video;
  return nullptr;
}

bool Session::Fail(const std::string& message)
{
  m_error = message;
  return false;
}

} // namespace sabr
