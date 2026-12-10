/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "protobuf/Reader.h"
#include "sabr/Request.h"

#include <map>

#include <gtest/gtest.h>

using namespace sabr;
using sabr::protobuf::Field;
using sabr::protobuf::Reader;
using Bytes = std::vector<uint8_t>;

namespace
{
/*! Every field of a message, by field number, in wire order. */
std::multimap<uint32_t, Field> Fields(const uint8_t* data, size_t size)
{
  std::multimap<uint32_t, Field> fields;
  Reader reader(data, size);
  Field field;
  while (reader.Next(field))
    fields.emplace(field.number, field);
  EXPECT_FALSE(reader.Failed());
  return fields;
}

std::multimap<uint32_t, Field> Fields(const Field& message)
{
  return Fields(message.data, message.size);
}

AbrRequest MinimalRequest()
{
  AbrRequest request;
  request.playerTimeMs = 5000;
  request.ustreamerConfig = {0xCA, 0xFE};
  request.audioFormats = {{140, 111, ""}};
  request.videoFormats = {{137, 222, "xt"}};
  request.client = {3, "20.10.38"};
  return request;
}
} // namespace

TEST(SabrRequest, EncodesTheTopLevelFields)
{
  const Bytes body = EncodeAbrRequest(MinimalRequest());
  const auto fields = Fields(body.data(), body.size());
  ASSERT_EQ(fields.count(1), 1u);
  EXPECT_EQ(fields.find(4)->second.value, 5000u);
  EXPECT_EQ(fields.find(5)->second.Bytes(), (Bytes{0xCA, 0xFE}));
  EXPECT_EQ(fields.count(2), 0u);
  EXPECT_EQ(fields.count(3), 0u);
  ASSERT_EQ(fields.count(16), 1u);
  ASSERT_EQ(fields.count(17), 1u);
  ASSERT_EQ(fields.count(19), 1u);
}

TEST(SabrRequest, EncodesTheClientAbrState)
{
  AbrRequest request = MinimalRequest();
  request.enabledTracks = TRACKS_AUDIO;
  const Bytes body = EncodeAbrRequest(request);
  const auto state = Fields(Fields(body.data(), body.size()).find(1)->second);
  EXPECT_EQ(state.find(18)->second.value, 1920u);
  EXPECT_EQ(state.find(19)->second.value, 1080u);
  EXPECT_EQ(state.find(28)->second.value, 5000u);
  EXPECT_EQ(state.find(40)->second.value, 1u);
}

TEST(SabrRequest, LeavesOutAnUnsetEstimateAndResolution)
{
  const Bytes body = EncodeAbrRequest(MinimalRequest());
  const auto state = Fields(Fields(body.data(), body.size()).find(1)->second);
  EXPECT_EQ(state.count(21), 0u);
  EXPECT_EQ(state.count(23), 0u);
}

TEST(SabrRequest, EncodesTheEstimateAndStickyResolution)
{
  AbrRequest request = MinimalRequest();
  request.bandwidthEstimate = 1250000;
  request.stickyResolution = 1080;
  const Bytes body = EncodeAbrRequest(request);
  const auto state = Fields(Fields(body.data(), body.size()).find(1)->second);
  EXPECT_EQ(state.find(21)->second.value, 1080u);
  EXPECT_EQ(state.find(23)->second.value, 1250000u);
}

TEST(SabrRequest, NamesTheAudioTrack)
{
  AbrRequest request = MinimalRequest();
  request.audioTrackId = "de.3";
  const Bytes body = EncodeAbrRequest(request);
  const auto state = Fields(Fields(body.data(), body.size()).find(1)->second);
  EXPECT_EQ(state.find(69)->second.String(), "de.3");
  const Bytes plain = EncodeAbrRequest(MinimalRequest());
  EXPECT_EQ(Fields(Fields(plain.data(), plain.size()).find(1)->second).count(69), 0u);
}

TEST(SabrRequest, EncodesPartialSegments)
{
  AbrRequest request = MinimalRequest();
  PartialSegment segment;
  segment.formatId = {137, 222, ""};
  segment.sequenceNumber = 7;
  segment.timeRange = {450000, 90000, 90000};
  segment.offset = 300000;
  request.partialSegments = {segment};
  const Bytes body = EncodeAbrRequest(request);
  const auto partial = Fields(Fields(body.data(), body.size()).find(6)->second);
  EXPECT_EQ(Fields(partial.find(1)->second).find(1)->second.value, 137u);
  EXPECT_EQ(partial.find(2)->second.value, 222u);
  EXPECT_EQ(partial.find(3)->second.value, 7u);
  EXPECT_EQ(Fields(partial.find(4)->second).find(1)->second.value, 450000u);
  EXPECT_EQ(partial.find(5)->second.value, 300000u);
  EXPECT_EQ(
      Fields(EncodeAbrRequest(MinimalRequest()).data(), EncodeAbrRequest(MinimalRequest()).size())
          .count(6),
      0u);
}

TEST(SabrRequest, EncodesSelectedFormats)
{
  const Bytes body = EncodeAbrRequest(MinimalRequest());
  const auto fields = Fields(body.data(), body.size());
  const auto audio = Fields(fields.find(16)->second);
  EXPECT_EQ(audio.find(1)->second.value, 140u);
  EXPECT_EQ(audio.find(2)->second.value, 111u);
  EXPECT_EQ(audio.count(3), 0u);
  const auto video = Fields(fields.find(17)->second);
  EXPECT_EQ(video.find(1)->second.value, 137u);
  EXPECT_EQ(video.find(3)->second.String(), "xt");
}

TEST(SabrRequest, EncodesTheStreamerContext)
{
  AbrRequest request = MinimalRequest();
  request.poToken = {1, 2};
  request.playbackCookie = {3, 4};
  request.contexts = {{5, {6, 7}}};
  request.unsentContextTypes = {8, 9};
  const Bytes body = EncodeAbrRequest(request);
  const auto context = Fields(Fields(body.data(), body.size()).find(19)->second);
  const auto client = Fields(context.find(1)->second);
  EXPECT_EQ(client.find(16)->second.value, 3u);
  EXPECT_EQ(client.find(17)->second.String(), "20.10.38");
  EXPECT_EQ(context.find(2)->second.Bytes(), (Bytes{1, 2}));
  EXPECT_EQ(context.find(3)->second.Bytes(), (Bytes{3, 4}));
  const auto sabrContext = Fields(context.find(5)->second);
  EXPECT_EQ(sabrContext.find(1)->second.value, 5u);
  EXPECT_EQ(sabrContext.find(2)->second.Bytes(), (Bytes{6, 7}));
  ASSERT_EQ(context.count(6), 2u);
}

TEST(SabrRequest, LeavesOutAnEmptyTokenAndCookie)
{
  const Bytes body = EncodeAbrRequest(MinimalRequest());
  const auto context = Fields(Fields(body.data(), body.size()).find(19)->second);
  EXPECT_EQ(context.count(2), 0u);
  EXPECT_EQ(context.count(3), 0u);
  EXPECT_EQ(context.count(5), 0u);
}

TEST(SabrRequest, EncodesBufferedRangesAndInitializedFormats)
{
  AbrRequest request = MinimalRequest();
  request.initializedFormats = {{140, 111, ""}};
  BufferedRange range;
  range.formatId = {140, 111, ""};
  range.startTimeMs = 0;
  range.durationMs = 10000;
  range.startSegmentIndex = 1;
  range.endSegmentIndex = 2;
  range.timeRange = {0, 441000, 44100};
  request.bufferedRanges = {range};
  const Bytes body = EncodeAbrRequest(request);
  const auto fields = Fields(body.data(), body.size());
  EXPECT_EQ(Fields(fields.find(2)->second).find(1)->second.value, 140u);
  const auto buffered = Fields(fields.find(3)->second);
  EXPECT_EQ(Fields(buffered.find(1)->second).find(1)->second.value, 140u);
  EXPECT_EQ(buffered.find(3)->second.value, 10000u);
  EXPECT_EQ(buffered.find(4)->second.value, 1u);
  EXPECT_EQ(buffered.find(5)->second.value, 2u);
  const auto timeRange = Fields(buffered.find(6)->second);
  EXPECT_EQ(timeRange.find(2)->second.value, 441000u);
  EXPECT_EQ(timeRange.find(3)->second.value, 44100u);
}
