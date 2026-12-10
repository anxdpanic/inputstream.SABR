/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "InputStream.h"

#include "ErrorMessage.h"
#include "sabr/Properties.h"

#include <chrono>
#include <cstring>

#include <kodi/General.h>

namespace sabr
{

namespace
{

constexpr std::chrono::milliseconds TRACK_TIMEOUT{20000};
constexpr std::chrono::milliseconds PACKET_WAIT{100};
constexpr const char* LOG_PREFIX = "inputstream.sabr: ";

/*! The track description of a stream, as Kodi's stream info. */
void DescribeTrack(const media::TrackInfo& track, kodi::addon::InputstreamInfo& info)
{
  info.SetCodecName(track.codec);
  info.SetExtraData(track.extraData);
  if (track.type == media::TrackType::VIDEO)
  {
    info.SetStreamType(INPUTSTREAM_TYPE_VIDEO);
    info.SetWidth(track.width);
    info.SetHeight(track.height);
  }
  else
  {
    info.SetStreamType(INPUTSTREAM_TYPE_AUDIO);
    info.SetChannels(track.channels);
    info.SetSampleRate(track.sampleRate);
    info.SetBitsPerSample(track.bitsPerSample);
  }
}

} // namespace

CInputStream::CInputStream(const kodi::addon::IInstanceInfo& instance)
  : kodi::addon::CInstanceInputStream(instance)
{
}

CInputStream::~CInputStream()
{
  Close();
}

void CInputStream::GetCapabilities(kodi::addon::InputstreamCapabilities& capabilities)
{
  capabilities.SetMask(INPUTSTREAM_SUPPORTS_IDEMUX | INPUTSTREAM_SUPPORTS_IDISPLAYTIME |
                       INPUTSTREAM_SUPPORTS_SEEK | INPUTSTREAM_SUPPORTS_PAUSE);
}

bool CInputStream::Open(const kodi::addon::InputstreamProperty& props)
{
  if (!StartDownload(props))
    return false;
  if (!m_downloader->WaitForTracks(TRACK_TIMEOUT))
  {
    ReportError(m_downloader->Failed() ? m_downloader->Error()
                                       : Error{ErrorKind::TRACKS_TIMEOUT, ""});
    Close();
    return false;
  }
  if (!CheckCodecs())
  {
    Close();
    return false;
  }
  kodi::Log(ADDON_LOG_INFO, "%splaying itags %d and %d", LOG_PREFIX, m_session->Audio().Id().itag,
            m_session->Video().Id().itag);
  return true;
}

void CInputStream::Close()
{
  if (m_downloader)
    m_downloader->Stop();
  m_downloader.reset();
  m_demuxer.reset();
  m_session.reset();
  m_transport.reset();
}

bool CInputStream::GetStreamIds(std::vector<unsigned int>& ids)
{
  ids = {demux::STREAM_VIDEO, demux::STREAM_AUDIO};
  return true;
}

bool CInputStream::GetStream(int streamid, kodi::addon::InputstreamInfo& info)
{
  media::TrackInfo track;
  if (!m_demuxer || !m_demuxer->Track(static_cast<demux::StreamId>(streamid), track))
    return false;
  DescribeTrack(track, info);
  return true;
}

DEMUX_PACKET* CInputStream::DemuxRead()
{
  if (!m_demuxer)
    return nullptr;
  demux::Packet packet;
  switch (m_demuxer->WaitForPacket(packet, PACKET_WAIT))
  {
    case demux::ReadResult::PACKET:
      return ToDemuxPacket(packet);
    case demux::ReadResult::WAITING:
      return AllocateDemuxPacket(0);
    case demux::ReadResult::ENDED:
    default:
      if (m_downloader->Failed())
        ReportError(m_downloader->Error());
      return nullptr;
  }
}

bool CInputStream::DemuxSeekTime(double time, bool backwards, double& startpts)
{
  if (!m_downloader)
    return false;
  const int64_t timeMs = static_cast<int64_t>(time);
  m_downloader->Seek(timeMs);
  m_lastPtsMs = timeMs;
  startpts = static_cast<double>(timeMs) * 1000;
  return true;
}

int CInputStream::GetTotalTime()
{
  return m_downloader ? static_cast<int>(m_downloader->DurationMs()) : 0;
}

/*! Reads the properties and starts the download thread; false (reported) when they are unusable. */
bool CInputStream::StartDownload(const kodi::addon::InputstreamProperty& props)
{
  PlaybackProperties playback;
  Error error;
  if (!ReadProperties(props.GetURL(), props.GetProperties(), playback, error))
  {
    ReportError(error);
    return false;
  }
  m_transport = std::make_unique<KodiTransport>(playback.userAgent);
  m_session = std::make_unique<Session>(playback.session, *m_transport);
  m_demuxer =
      std::make_unique<demux::Demuxer>(playback.session.audioFormat, playback.session.videoFormat);
  m_downloader = std::make_unique<player::Downloader>(*m_session, *m_demuxer);
  m_downloader->Start();
  return true;
}

/*! Whether Kodi can decode both streams; reports the first it can't. */
bool CInputStream::CheckCodecs()
{
  for (demux::StreamId stream : {demux::STREAM_VIDEO, demux::STREAM_AUDIO})
  {
    media::TrackInfo track;
    m_demuxer->Track(stream, track);
    if (track.codec.empty())
    {
      ReportError(Error{stream == demux::STREAM_VIDEO ? ErrorKind::VIDEO_CODEC_UNSUPPORTED
                                                      : ErrorKind::AUDIO_CODEC_UNSUPPORTED,
                        ""});
      return false;
    }
  }
  return true;
}

DEMUX_PACKET* CInputStream::ToDemuxPacket(const demux::Packet& packet)
{
  DEMUX_PACKET* out = AllocateDemuxPacket(static_cast<int>(packet.data.size()));
  if (!out)
    return nullptr;
  std::memcpy(out->pData, packet.data.data(), packet.data.size());
  out->iSize = static_cast<int>(packet.data.size());
  out->iStreamId = packet.stream;
  out->dts = static_cast<double>(packet.dtsUs);
  out->pts = static_cast<double>(packet.ptsUs);
  out->duration = static_cast<double>(packet.durationUs);
  out->dispTime = static_cast<int>(packet.ptsUs / 1000);
  out->recoveryPoint = packet.keyframe;
  m_lastPtsMs = packet.ptsUs / 1000;
  m_downloader->SetPlayerTime(m_lastPtsMs);
  return out;
}

void CInputStream::ReportError(const Error& error)
{
  kodi::Log(ADDON_LOG_ERROR, "%s%s", LOG_PREFIX, Describe(error).c_str());
  kodi::QueueNotification(QUEUE_ERROR, kodi::addon::GetAddonInfo("name"), LocalizedMessage(error));
}

} // namespace sabr
