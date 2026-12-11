/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "protobuf/Writer.h"
#include "sabr/Messages.h"

#include <gtest/gtest.h>

using namespace sabr;
using sabr::protobuf::Writer;
using Bytes = std::vector<uint8_t>;

namespace
{
Writer FormatIdMessage(int itag, uint64_t lastModified, const std::string& xtags)
{
  Writer id;
  id.Varint(1, itag);
  id.Varint(2, lastModified);
  if (!xtags.empty())
    id.String(3, xtags);
  return id;
}

const Bytes MALFORMED{0x08};
} // namespace

TEST(SabrMessages, DecodesMediaHeader)
{
  Writer range;
  range.Varint(1, 90000);
  range.Varint(2, 45000);
  range.Varint(3, 90000);
  Writer writer;
  writer.Varint(1, 3);
  writer.String(2, "b7mjp7MDx_w");
  writer.Varint(3, 137);
  writer.Varint(4, 1700000000000000);
  writer.Varint(8, 0);
  writer.Varint(9, 12);
  writer.Varint(11, 1000);
  writer.Varint(12, 500);
  writer.Message(13, FormatIdMessage(137, 1700000000000000, "CgcSBWVuLVVT"));
  writer.Varint(14, 4096);
  writer.Message(15, range);
  writer.Varint(99, 1); // unknown fields are skipped

  MediaHeader header;
  ASSERT_TRUE(DecodeMediaHeader(writer.Data(), header));
  EXPECT_EQ(header.headerId, 3u);
  EXPECT_EQ(header.videoId, "b7mjp7MDx_w");
  EXPECT_EQ(header.itag, 137);
  EXPECT_FALSE(header.isInitSegment);
  EXPECT_EQ(header.sequenceNumber, 12);
  EXPECT_EQ(header.startMs, 1000);
  EXPECT_EQ(header.durationMs, 500);
  EXPECT_EQ(header.formatId.itag, 137);
  EXPECT_EQ(header.formatId.lastModified, 1700000000000000u);
  EXPECT_EQ(header.formatId.xtags, "CgcSBWVuLVVT");
  EXPECT_EQ(header.contentLength, 4096);
  EXPECT_EQ(header.timeRange.startTicks, 90000);
  EXPECT_EQ(header.timeRange.durationTicks, 45000);
  EXPECT_EQ(header.timeRange.timescale, 90000);
}

TEST(SabrMessages, DecodesAResumedPartsOffset)
{
  Writer writer;
  writer.Varint(1, 2);
  writer.Varint(9, 7);
  writer.Varint(17, 300000);
  writer.Varint(18, 120000);
  MediaHeader header;
  ASSERT_TRUE(DecodeMediaHeader(writer.Data(), header));
  EXPECT_EQ(header.offsetFromStartOfSegment, 300000);
  EXPECT_EQ(header.partialBytesToReturn, 120000);
}

TEST(SabrMessages, DecodesInitSegmentHeader)
{
  Writer writer;
  writer.Varint(1, 0);
  writer.Varint(8, 1);
  MediaHeader header;
  ASSERT_TRUE(DecodeMediaHeader(writer.Data(), header));
  EXPECT_TRUE(header.isInitSegment);
  EXPECT_EQ(header.sequenceNumber, 0);
}

TEST(SabrMessages, RejectsMalformedNestedFormatId)
{
  Writer writer;
  writer.Bytes(13, MALFORMED);
  MediaHeader header;
  EXPECT_FALSE(DecodeMediaHeader(writer.Data(), header));
}

TEST(SabrMessages, DecodesFormatInitializationMetadata)
{
  Writer writer;
  writer.String(1, "b7mjp7MDx_w");
  writer.Message(2, FormatIdMessage(140, 42, ""));
  writer.Varint(3, 212000);
  writer.Varint(4, 22);
  writer.String(5, "audio/mp4; codecs=\"mp4a.40.2\"");
  FormatInitializationMetadata metadata;
  ASSERT_TRUE(DecodeFormatInitializationMetadata(writer.Data(), metadata));
  EXPECT_EQ(metadata.formatId.itag, 140);
  EXPECT_EQ(metadata.formatId.lastModified, 42u);
  EXPECT_EQ(metadata.endTimeMs, 212000);
  EXPECT_EQ(metadata.endSegmentNumber, 22);
  EXPECT_EQ(metadata.mimeType, "audio/mp4; codecs=\"mp4a.40.2\"");
}

TEST(SabrMessages, DecodesNextRequestPolicy)
{
  Writer writer;
  writer.Varint(1, 15000);
  writer.Varint(2, 12000);
  writer.Varint(4, 250);
  writer.Bytes(7, {1, 2, 3});
  NextRequestPolicy policy;
  ASSERT_TRUE(DecodeNextRequestPolicy(writer.Data(), policy));
  EXPECT_EQ(policy.targetAudioReadaheadMs, 15000);
  EXPECT_EQ(policy.targetVideoReadaheadMs, 12000);
  EXPECT_EQ(policy.backoffTimeMs, 250);
  EXPECT_EQ(policy.playbackCookie, (Bytes{1, 2, 3}));
}

TEST(SabrMessages, DecodesSabrRedirect)
{
  Writer writer;
  writer.String(1, "https://rr1---sn-example.googlevideo.com/videoplayback?x=1");
  SabrRedirect redirect;
  ASSERT_TRUE(DecodeSabrRedirect(writer.Data(), redirect));
  EXPECT_EQ(redirect.url, "https://rr1---sn-example.googlevideo.com/videoplayback?x=1");
}

TEST(SabrMessages, DecodesSabrError)
{
  Writer writer;
  writer.String(1, "sabr.malformed_config");
  writer.Varint(2, 3);
  SabrError error;
  ASSERT_TRUE(DecodeSabrError(writer.Data(), error));
  EXPECT_EQ(error.type, "sabr.malformed_config");
  EXPECT_EQ(error.code, 3);
}

TEST(SabrMessages, DecodesSabrSeek)
{
  Writer writer;
  writer.Varint(1, 450000);
  writer.Varint(2, 90000);
  SabrSeek seek;
  ASSERT_TRUE(DecodeSabrSeek(writer.Data(), seek));
  EXPECT_EQ(seek.TimeMs(), 5000);
}

TEST(SabrMessages, SeekWithoutTimescaleIsZero)
{
  SabrSeek seek;
  seek.seekMediaTime = 1234;
  EXPECT_EQ(seek.TimeMs(), 0);
}

TEST(SabrMessages, DecodesAReloadToken)
{
  Writer params;
  params.String(1, "reload-token");
  Writer context;
  context.Message(1, params);
  ReloadPlayerResponse reload;
  ASSERT_TRUE(DecodeReloadPlayerResponse(context.Data(), reload));
  EXPECT_EQ(reload.token, "reload-token");
}

TEST(SabrMessages, DecodesAReloadWithoutAToken)
{
  ReloadPlayerResponse reload;
  ASSERT_TRUE(DecodeReloadPlayerResponse({}, reload));
  EXPECT_TRUE(reload.token.empty());
}

TEST(SabrMessages, DecodesStreamProtectionStatus)
{
  Writer writer;
  writer.Varint(1, 3);
  writer.Varint(2, 2);
  StreamProtectionStatus status;
  ASSERT_TRUE(DecodeStreamProtectionStatus(writer.Data(), status));
  EXPECT_EQ(status.status, 3);
  EXPECT_EQ(status.maxRetries, 2);
}

TEST(SabrMessages, DecodesSabrContextUpdate)
{
  Writer writer;
  writer.Varint(1, 5);
  writer.Varint(2, 1);
  writer.Bytes(3, {9, 8, 7});
  writer.Bool(4, true);
  writer.Varint(5, 2);
  SabrContextUpdate update;
  ASSERT_TRUE(DecodeSabrContextUpdate(writer.Data(), update));
  EXPECT_EQ(update.type, 5);
  EXPECT_EQ(update.scope, 1);
  EXPECT_EQ(update.value, (Bytes{9, 8, 7}));
  EXPECT_TRUE(update.sendByDefault);
  EXPECT_EQ(update.writePolicy, 2);
}

TEST(SabrMessages, DecodesSabrContextSendingPolicy)
{
  Writer writer;
  writer.Varint(1, 5);
  writer.Varint(1, 6);
  writer.Varint(2, 7);
  writer.Varint(3, 8);
  SabrContextSendingPolicy policy;
  ASSERT_TRUE(DecodeSabrContextSendingPolicy(writer.Data(), policy));
  EXPECT_EQ(policy.startPolicy, (std::vector<int32_t>{5, 6}));
  EXPECT_EQ(policy.stopPolicy, (std::vector<int32_t>{7}));
  EXPECT_EQ(policy.discardPolicy, (std::vector<int32_t>{8}));
}

TEST(SabrMessages, RejectsMalformedPayload)
{
  SabrError error;
  EXPECT_FALSE(DecodeSabrError(MALFORMED, error));
}

TEST(SabrMessages, DecodesMediaChunk)
{
  MediaChunk chunk;
  ASSERT_TRUE(DecodeMediaChunk({4, 0xAA, 0xBB}, chunk));
  EXPECT_EQ(chunk.headerId, 4u);
  EXPECT_EQ(chunk.dataOffset, 1u);
}

TEST(SabrMessages, DecodesMediaChunkWithTwoByteHeaderId)
{
  MediaChunk chunk;
  // 200 as a UMP varint: 0x80 | (200 & 0x3F), 200 >> 6.
  ASSERT_TRUE(DecodeMediaChunk({0x80 | 8, 3, 0xAA}, chunk));
  EXPECT_EQ(chunk.headerId, 200u);
  EXPECT_EQ(chunk.dataOffset, 2u);
}

TEST(SabrMessages, RejectsEmptyMediaChunk)
{
  MediaChunk chunk;
  EXPECT_FALSE(DecodeMediaChunk({}, chunk));
  EXPECT_FALSE(DecodeMediaChunk({0x80}, chunk));
}

TEST(SabrMessages, ComparesFormatIds)
{
  FormatId a{137, 5, "x"};
  FormatId b{137, 5, "x"};
  EXPECT_EQ(a, b);
  b.xtags.clear();
  EXPECT_NE(a, b);
}

TEST(SabrMessages, PrefersTheHeadersMilliseconds)
{
  MediaHeader header;
  header.startMs = 5000;
  header.durationMs = 5000;
  header.timeRange = {1, 2, 3};
  EXPECT_EQ(header.SegmentStartMs(), 5000);
  EXPECT_EQ(header.SegmentDurationMs(), 5000);
}

TEST(SabrMessages, TakesSegmentTimesFromTheTimeRange)
{
  // As a reply carried them: segment 2 of a 15360-tick video format.
  MediaHeader header;
  header.timeRange = {51712, 66560, 15360};
  EXPECT_EQ(header.SegmentStartMs(), 3366);
  EXPECT_EQ(header.SegmentDurationMs(), 7700 - 3366);
}

TEST(SabrMessages, HasNoSegmentTimesWithoutEither)
{
  MediaHeader header;
  EXPECT_EQ(header.SegmentStartMs(), 0);
  EXPECT_EQ(header.SegmentDurationMs(), 0);
}

TEST(SabrMessages, DecodesLiveMetadata)
{
  // As a 24/7 stream sent it: head 3059239 at 15296201333 ms, a 12-hour window in microseconds.
  Writer writer;
  writer.String(1, "1");
  writer.Varint(3, 3059239);
  writer.Varint(4, 15296201333);
  writer.Varint(5, 1796985693681);
  writer.Varint(12, 15253001333333);
  writer.Varint(13, 1000000);
  writer.Varint(14, 15296191333333);
  writer.Varint(15, 1000000);
  LiveMetadata live;
  ASSERT_TRUE(DecodeLiveMetadata(writer.Data(), live));
  EXPECT_EQ(live.headSequenceNumber, 3059239);
  EXPECT_EQ(live.headTimeMs, 15296201333);
  EXPECT_EQ(live.wallTimeMs, 1796985693681);
  EXPECT_EQ(live.minSeekableMs, 15253001333);
  EXPECT_EQ(live.maxSeekableMs, 15296191333);
  EXPECT_FALSE(live.postLiveDvr);
}

TEST(SabrMessages, DecodesTheEndOfABroadcast)
{
  Writer writer;
  writer.Varint(8, 1);
  LiveMetadata live;
  ASSERT_TRUE(DecodeLiveMetadata(writer.Data(), live));
  EXPECT_TRUE(live.postLiveDvr);
  EXPECT_EQ(live.minSeekableMs, 0);
}
