/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "Request.h"

#include "protobuf/Writer.h"

namespace sabr
{

using protobuf::Writer;

namespace
{

Writer EncodeFormatId(const FormatId& id)
{
  Writer writer;
  writer.Varint(1, static_cast<uint64_t>(id.itag));
  if (id.lastModified)
    writer.Varint(2, id.lastModified);
  if (!id.xtags.empty())
    writer.String(3, id.xtags);
  return writer;
}

Writer EncodeTimeRange(const TimeRange& range)
{
  Writer writer;
  writer.Varint(1, static_cast<uint64_t>(range.startTicks));
  writer.Varint(2, static_cast<uint64_t>(range.durationTicks));
  writer.Varint(3, static_cast<uint64_t>(range.timescale));
  return writer;
}

Writer EncodeClientAbrState(const AbrRequest& request)
{
  Writer writer;
  writer.Varint(18, static_cast<uint64_t>(request.viewportWidth));
  writer.Varint(19, static_cast<uint64_t>(request.viewportHeight));
  if (request.stickyResolution)
    writer.Varint(21, static_cast<uint64_t>(request.stickyResolution));
  if (request.bandwidthEstimate)
    writer.Varint(23, request.bandwidthEstimate);
  writer.Varint(28, static_cast<uint64_t>(request.playerTimeMs));
  writer.Varint(40, static_cast<uint64_t>(request.enabledTracks));
  if (!request.audioTrackId.empty())
    writer.String(69, request.audioTrackId);
  return writer;
}

Writer EncodeBufferedRange(const BufferedRange& range)
{
  Writer writer;
  writer.Message(1, EncodeFormatId(range.formatId));
  writer.Varint(2, static_cast<uint64_t>(range.startTimeMs));
  writer.Varint(3, static_cast<uint64_t>(range.durationMs));
  writer.Varint(4, static_cast<uint64_t>(range.startSegmentIndex));
  writer.Varint(5, static_cast<uint64_t>(range.endSegmentIndex));
  if (range.timeRange.timescale)
    writer.Message(6, EncodeTimeRange(range.timeRange));
  return writer;
}

Writer EncodePartialSegment(const PartialSegment& segment)
{
  Writer writer;
  writer.Message(1, EncodeFormatId(segment.formatId));
  if (segment.formatId.lastModified)
    writer.Varint(2, segment.formatId.lastModified);
  writer.Varint(3, static_cast<uint64_t>(segment.sequenceNumber));
  if (segment.timeRange.timescale)
    writer.Message(4, EncodeTimeRange(segment.timeRange));
  writer.Varint(5, static_cast<uint64_t>(segment.offset));
  return writer;
}

Writer EncodeClientInfo(const ClientInfo& client)
{
  Writer writer;
  writer.Varint(16, static_cast<uint64_t>(client.clientName));
  writer.String(17, client.clientVersion);
  return writer;
}

Writer EncodeSabrContext(const SabrContext& context)
{
  Writer writer;
  writer.Varint(1, static_cast<uint64_t>(context.type));
  writer.Bytes(2, context.value);
  return writer;
}

Writer EncodeStreamerContext(const AbrRequest& request)
{
  Writer writer;
  writer.Message(1, EncodeClientInfo(request.client));
  if (!request.poToken.empty())
    writer.Bytes(2, request.poToken);
  if (!request.playbackCookie.empty())
    writer.Bytes(3, request.playbackCookie);
  for (const SabrContext& context : request.contexts)
    writer.Message(5, EncodeSabrContext(context));
  for (int32_t type : request.unsentContextTypes)
    writer.Varint(6, static_cast<uint64_t>(type));
  return writer;
}

void WriteFormatIds(Writer& writer, uint32_t field, const std::vector<FormatId>& ids)
{
  for (const FormatId& id : ids)
    writer.Message(field, EncodeFormatId(id));
}

} // namespace

std::vector<uint8_t> EncodeAbrRequest(const AbrRequest& request)
{
  Writer writer;
  writer.Message(1, EncodeClientAbrState(request));
  WriteFormatIds(writer, 2, request.initializedFormats);
  for (const BufferedRange& range : request.bufferedRanges)
    writer.Message(3, EncodeBufferedRange(range));
  writer.Varint(4, static_cast<uint64_t>(request.playerTimeMs));
  writer.Bytes(5, request.ustreamerConfig);
  for (const PartialSegment& segment : request.partialSegments)
    writer.Message(6, EncodePartialSegment(segment));
  WriteFormatIds(writer, 16, request.audioFormats);
  WriteFormatIds(writer, 17, request.videoFormats);
  writer.Message(19, EncodeStreamerContext(request));
  return writer.Data();
}

} // namespace sabr
