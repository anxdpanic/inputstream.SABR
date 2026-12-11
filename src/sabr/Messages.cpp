/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "Messages.h"

#include "protobuf/Reader.h"
#include "ump/PartParser.h"

namespace sabr
{

using protobuf::Field;
using protobuf::Reader;

namespace
{

/*! Calls handle(field) for each field of a message; false when the message is malformed. */
template<typename Handler>
bool ForEachField(Reader reader, Handler handle)
{
  Field field;
  while (reader.Next(field))
    handle(field);
  return !reader.Failed();
}

template<typename Handler>
bool ForEachField(const std::vector<uint8_t>& payload, Handler handle)
{
  return ForEachField(Reader(payload), handle);
}

bool DecodeFormatId(const Field& field, FormatId& id)
{
  return ForEachField(field.Message(),
                      [&id](const Field& f)
                      {
                        if (f.number == 1)
                          id.itag = static_cast<int32_t>(f.value);
                        else if (f.number == 2)
                          id.lastModified = f.value;
                        else if (f.number == 3)
                          id.xtags = f.String();
                      });
}

bool DecodeTimeRange(const Field& field, TimeRange& range)
{
  return ForEachField(field.Message(),
                      [&range](const Field& f)
                      {
                        if (f.number == 1)
                          range.startTicks = static_cast<int64_t>(f.value);
                        else if (f.number == 2)
                          range.durationTicks = static_cast<int64_t>(f.value);
                        else if (f.number == 3)
                          range.timescale = static_cast<int32_t>(f.value);
                      });
}

} // namespace

bool FormatId::operator==(const FormatId& other) const
{
  return itag == other.itag && lastModified == other.lastModified && xtags == other.xtags;
}

int64_t MediaHeader::SegmentStartMs() const
{
  if (startMs || !timeRange.timescale)
    return startMs;
  return timeRange.startTicks * 1000 / timeRange.timescale;
}

int64_t MediaHeader::SegmentDurationMs() const
{
  if (durationMs || !timeRange.timescale)
    return durationMs;
  // From the end, so consecutive segments' rounded times meet.
  const int64_t endMs =
      (timeRange.startTicks + timeRange.durationTicks) * 1000 / timeRange.timescale;
  return endMs - SegmentStartMs();
}

int64_t SabrSeek::TimeMs() const
{
  return timescale ? seekMediaTime * 1000 / timescale : 0;
}

bool DecodeMediaHeader(const std::vector<uint8_t>& payload, MediaHeader& header)
{
  bool nestedOk = true;
  const bool ok = ForEachField(payload,
                               [&](const Field& f)
                               {
                                 switch (f.number)
                                 {
                                   case 1:
                                     header.headerId = static_cast<uint32_t>(f.value);
                                     break;
                                   case 2:
                                     header.videoId = f.String();
                                     break;
                                   case 3:
                                     header.itag = static_cast<int32_t>(f.value);
                                     break;
                                   case 4:
                                     header.lastModified = f.value;
                                     break;
                                   case 5:
                                     header.xtags = f.String();
                                     break;
                                   case 7:
                                     header.compression = static_cast<int32_t>(f.value);
                                     break;
                                   case 8:
                                     header.isInitSegment = f.value != 0;
                                     break;
                                   case 9:
                                     header.sequenceNumber = static_cast<int32_t>(f.value);
                                     break;
                                   case 11:
                                     header.startMs = static_cast<int64_t>(f.value);
                                     break;
                                   case 12:
                                     header.durationMs = static_cast<int64_t>(f.value);
                                     break;
                                   case 13:
                                     nestedOk = DecodeFormatId(f, header.formatId) && nestedOk;
                                     break;
                                   case 14:
                                     header.contentLength = static_cast<int64_t>(f.value);
                                     break;
                                   case 15:
                                     nestedOk = DecodeTimeRange(f, header.timeRange) && nestedOk;
                                     break;
                                   case 17:
                                     header.offsetFromStartOfSegment =
                                         static_cast<int64_t>(f.value);
                                     break;
                                   case 18:
                                     header.partialBytesToReturn = static_cast<int64_t>(f.value);
                                     break;
                                 }
                               });
  return ok && nestedOk;
}

bool DecodeFormatInitializationMetadata(const std::vector<uint8_t>& payload,
                                        FormatInitializationMetadata& metadata)
{
  bool nestedOk = true;
  const bool ok = ForEachField(payload,
                               [&](const Field& f)
                               {
                                 if (f.number == 1)
                                   metadata.videoId = f.String();
                                 else if (f.number == 2)
                                   nestedOk = DecodeFormatId(f, metadata.formatId) && nestedOk;
                                 else if (f.number == 3)
                                   metadata.endTimeMs = static_cast<int64_t>(f.value);
                                 else if (f.number == 4)
                                   metadata.endSegmentNumber = static_cast<int64_t>(f.value);
                                 else if (f.number == 5)
                                   metadata.mimeType = f.String();
                               });
  return ok && nestedOk;
}

bool DecodeNextRequestPolicy(const std::vector<uint8_t>& payload, NextRequestPolicy& policy)
{
  return ForEachField(payload,
                      [&policy](const Field& f)
                      {
                        if (f.number == 1)
                          policy.targetAudioReadaheadMs = static_cast<int32_t>(f.value);
                        else if (f.number == 2)
                          policy.targetVideoReadaheadMs = static_cast<int32_t>(f.value);
                        else if (f.number == 4)
                          policy.backoffTimeMs = static_cast<int32_t>(f.value);
                        else if (f.number == 7)
                          policy.playbackCookie = f.Bytes();
                      });
}

bool DecodeSabrRedirect(const std::vector<uint8_t>& payload, SabrRedirect& redirect)
{
  return ForEachField(payload,
                      [&redirect](const Field& f)
                      {
                        if (f.number == 1)
                          redirect.url = f.String();
                      });
}

bool DecodeSabrError(const std::vector<uint8_t>& payload, SabrError& error)
{
  return ForEachField(payload,
                      [&error](const Field& f)
                      {
                        if (f.number == 1)
                          error.type = f.String();
                        else if (f.number == 2)
                          error.code = static_cast<int32_t>(f.value);
                      });
}

namespace
{
/*! Ticks at a timescale in milliseconds; 0 without a timescale. */
int64_t TicksToMs(int64_t ticks, int64_t timescale)
{
  return timescale > 0 ? ticks / timescale * 1000 + ticks % timescale * 1000 / timescale : 0;
}
} // namespace

bool DecodeLiveMetadata(const std::vector<uint8_t>& payload, LiveMetadata& live)
{
  // 3 head_sequence_number, 4 head_time_ms, 5 wall_time_ms, 8 post_live_dvr,
  // 12/13 min_seekable_time_ticks/timescale, 14/15 max_seekable_time_ticks/timescale.
  int64_t minTicks = 0, minScale = 0, maxTicks = 0, maxScale = 0;
  const bool ok = ForEachField(payload,
                               [&](const Field& f)
                               {
                                 const int64_t value = static_cast<int64_t>(f.value);
                                 switch (f.number)
                                 {
                                   case 3:
                                     live.headSequenceNumber = value;
                                     break;
                                   case 4:
                                     live.headTimeMs = value;
                                     break;
                                   case 5:
                                     live.wallTimeMs = value;
                                     break;
                                   case 8:
                                     live.postLiveDvr = value != 0;
                                     break;
                                   case 12:
                                     minTicks = value;
                                     break;
                                   case 13:
                                     minScale = value;
                                     break;
                                   case 14:
                                     maxTicks = value;
                                     break;
                                   case 15:
                                     maxScale = value;
                                     break;
                                 }
                               });
  live.minSeekableMs = TicksToMs(minTicks, minScale);
  live.maxSeekableMs = TicksToMs(maxTicks, maxScale);
  return ok;
}

bool DecodeSabrSeek(const std::vector<uint8_t>& payload, SabrSeek& seek)
{
  return ForEachField(payload,
                      [&seek](const Field& f)
                      {
                        if (f.number == 1)
                          seek.seekMediaTime = static_cast<int64_t>(f.value);
                        else if (f.number == 2)
                          seek.timescale = static_cast<int32_t>(f.value);
                        else if (f.number == 3)
                          seek.source = static_cast<int32_t>(f.value);
                      });
}

bool DecodeReloadPlayerResponse(const std::vector<uint8_t>& payload, ReloadPlayerResponse& reload)
{
  // ReloadPlaybackContext: 1 reload_playback_params, a ReloadPlaybackParams: 1 token.
  bool nestedOk = true;
  const bool ok = ForEachField(payload,
                               [&](const Field& f)
                               {
                                 if (f.number != 1)
                                   return;
                                 nestedOk = ForEachField(f.Message(),
                                                         [&reload](const Field& params)
                                                         {
                                                           if (params.number == 1)
                                                             reload.token = params.String();
                                                         }) &&
                                            nestedOk;
                               });
  return ok && nestedOk;
}

bool DecodeStreamProtectionStatus(const std::vector<uint8_t>& payload,
                                  StreamProtectionStatus& status)
{
  return ForEachField(payload,
                      [&status](const Field& f)
                      {
                        if (f.number == 1)
                          status.status = static_cast<int32_t>(f.value);
                        else if (f.number == 2)
                          status.maxRetries = static_cast<int32_t>(f.value);
                      });
}

bool DecodeSabrContextUpdate(const std::vector<uint8_t>& payload, SabrContextUpdate& update)
{
  return ForEachField(payload,
                      [&update](const Field& f)
                      {
                        if (f.number == 1)
                          update.type = static_cast<int32_t>(f.value);
                        else if (f.number == 2)
                          update.scope = static_cast<int32_t>(f.value);
                        else if (f.number == 3)
                          update.value = f.Bytes();
                        else if (f.number == 4)
                          update.sendByDefault = f.value != 0;
                        else if (f.number == 5)
                          update.writePolicy = static_cast<int32_t>(f.value);
                      });
}

bool DecodeSabrContextSendingPolicy(const std::vector<uint8_t>& payload,
                                    SabrContextSendingPolicy& policy)
{
  return ForEachField(payload,
                      [&policy](const Field& f)
                      {
                        if (f.number == 1)
                          policy.startPolicy.push_back(static_cast<int32_t>(f.value));
                        else if (f.number == 2)
                          policy.stopPolicy.push_back(static_cast<int32_t>(f.value));
                        else if (f.number == 3)
                          policy.discardPolicy.push_back(static_cast<int32_t>(f.value));
                      });
}

bool DecodeMediaChunk(const std::vector<uint8_t>& payload, MediaChunk& chunk)
{
  if (payload.empty())
    return false;
  const size_t length = ump::VarintLength(payload[0]);
  if (payload.size() < length)
    return false;
  chunk.headerId = static_cast<uint32_t>(ump::DecodeVarint(payload.data()));
  chunk.dataOffset = length;
  return true;
}

} // namespace sabr
