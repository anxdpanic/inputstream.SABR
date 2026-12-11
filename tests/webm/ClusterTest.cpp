/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "webm/Cluster.h"
#include "webm/WebmBuilder.h"

#include <gtest/gtest.h>

using namespace sabr;
using namespace webmtest;

namespace
{

/*! A block's payload: track number vint, relative time, flags, then the frame. */
Bytes BlockPayload(uint8_t track, int16_t relativeTime, uint8_t flags, const Bytes& frame)
{
  return Cat({{static_cast<uint8_t>(0x80 | track), static_cast<uint8_t>(relativeTime >> 8),
               static_cast<uint8_t>(relativeTime), flags},
              frame});
}

Bytes SimpleBlock(uint8_t track, int16_t relativeTime, bool keyframe, const Bytes& frame)
{
  return MakeElement(0xA3, BlockPayload(track, relativeTime, keyframe ? 0x80 : 0x00, frame));
}

Bytes Cluster(uint64_t timecode, const Bytes& blocks)
{
  return MakeElement(0x1F43B675, Cat({MakeUnsigned(0xE7, timecode), blocks}));
}

media::TrackInfo Track(uint32_t defaultDuration = 0)
{
  media::TrackInfo track;
  track.trackId = 1;
  track.timescale = 1000;
  track.defaultSampleDuration = defaultDuration;
  return track;
}

std::vector<media::Sample> Parse(const Bytes& segment, const media::TrackInfo& track)
{
  std::vector<media::Sample> samples;
  EXPECT_TRUE(webm::ParseClusters(segment.data(), segment.size(), track, samples));
  return samples;
}

} // namespace

TEST(WebmCluster, ReadsSimpleBlocks)
{
  const Bytes segment =
      Cluster(417, Cat({SimpleBlock(1, 0, true, {1, 2}), SimpleBlock(1, 17, false, {3})}));
  const auto samples = Parse(segment, Track(17));
  ASSERT_EQ(samples.size(), 2u);
  EXPECT_EQ(samples[0].dts, 417);
  EXPECT_EQ(samples[0].pts, 417);
  EXPECT_TRUE(samples[0].keyframe);
  EXPECT_EQ(samples[0].size, 2u);
  EXPECT_EQ(segment[samples[0].offset], 1);
  EXPECT_EQ(samples[1].pts, 434);
  EXPECT_FALSE(samples[1].keyframe);
  EXPECT_EQ(segment[samples[1].offset], 3);
}

TEST(WebmCluster, ReadsSeveralClusters)
{
  const Bytes segment =
      Cat({Cluster(0, SimpleBlock(1, 0, true, {1})), Cluster(1000, SimpleBlock(1, 5, true, {2}))});
  const auto samples = Parse(segment, Track());
  ASSERT_EQ(samples.size(), 2u);
  EXPECT_EQ(samples[1].pts, 1005);
  EXPECT_EQ(segment[samples[1].offset], 2);
}

TEST(WebmCluster, TimesDurationsFromTheNextBlock)
{
  // Opus without a DefaultDuration: 20 ms frames, the last one taking the previous one's length.
  const Bytes segment = Cluster(0, Cat({SimpleBlock(1, 0, true, {1}), SimpleBlock(1, 21, true, {2}),
                                        SimpleBlock(1, 41, true, {3})}));
  const auto samples = Parse(segment, Track());
  ASSERT_EQ(samples.size(), 3u);
  EXPECT_EQ(samples[0].duration, 21u);
  EXPECT_EQ(samples[1].duration, 20u);
  EXPECT_EQ(samples[2].duration, 20u);
}

TEST(WebmCluster, GivesTheLastBlockTheDefaultDuration)
{
  const Bytes segment =
      Cluster(0, Cat({SimpleBlock(1, 0, true, {1}), SimpleBlock(1, 17, false, {2})}));
  const auto samples = Parse(segment, Track(16));
  ASSERT_EQ(samples.size(), 2u);
  EXPECT_EQ(samples[0].duration, 17u);
  EXPECT_EQ(samples[1].duration, 16u);
}

TEST(WebmCluster, ReadsBlockGroups)
{
  const Bytes keyGroup = MakeElement(
      0xA0, Cat({MakeElement(0xA1, BlockPayload(1, 0, 0, {7})), MakeUnsigned(0x9B, 40)}));
  const Bytes deltaGroup = MakeElement(
      0xA0, Cat({MakeElement(0xA1, BlockPayload(1, 40, 0, {8})), MakeUnsigned(0xFB, 40)}));
  const Bytes segment = Cluster(0, Cat({keyGroup, deltaGroup}));
  const auto samples = Parse(segment, Track());
  ASSERT_EQ(samples.size(), 2u);
  EXPECT_TRUE(samples[0].keyframe);
  EXPECT_EQ(samples[0].duration, 40u);
  EXPECT_FALSE(samples[1].keyframe);
  EXPECT_EQ(segment[samples[1].offset], 8);
}

TEST(WebmCluster, SkipsOtherTracks)
{
  const Bytes segment =
      Cluster(0, Cat({SimpleBlock(2, 0, true, {9}), SimpleBlock(1, 0, true, {1})}));
  const auto samples = Parse(segment, Track());
  ASSERT_EQ(samples.size(), 1u);
  EXPECT_EQ(segment[samples[0].offset], 1);
}

TEST(WebmCluster, HandlesNegativeRelativeTimes)
{
  const Bytes segment = Cluster(1000, SimpleBlock(1, -10, true, {1}));
  const auto samples = Parse(segment, Track(20));
  ASSERT_EQ(samples.size(), 1u);
  EXPECT_EQ(samples[0].pts, 990);
}

TEST(WebmCluster, RefusesLacedBlocks)
{
  const Bytes segment = Cluster(0, MakeElement(0xA3, BlockPayload(1, 0, 0x80 | 0x02, {2, 1, 1})));
  std::vector<media::Sample> samples;
  media::TrackInfo track = Track();
  EXPECT_FALSE(webm::ParseClusters(segment.data(), segment.size(), track, samples));
}

TEST(WebmCluster, RefusesACutOffBlock)
{
  Bytes segment = Cluster(0, SimpleBlock(1, 0, true, {1, 2, 3, 4}));
  segment.resize(segment.size() - 2);
  std::vector<media::Sample> samples;
  media::TrackInfo track = Track();
  EXPECT_FALSE(webm::ParseClusters(segment.data(), segment.size(), track, samples));
}

TEST(WebmCluster, RefusesAShortBlockHeader)
{
  const Bytes segment = Cluster(0, MakeElement(0xA3, {0x81, 0x00}));
  std::vector<media::Sample> samples;
  media::TrackInfo track = Track();
  EXPECT_FALSE(webm::ParseClusters(segment.data(), segment.size(), track, samples));
}

TEST(WebmCluster, ReadsTheBlocksThatHaveArrivedButTheLast)
{
  const Bytes segment =
      Cluster(0, Cat({SimpleBlock(1, 0, true, {1}), SimpleBlock(1, 20, false, {2}),
                      SimpleBlock(1, 40, false, {3}), SimpleBlock(1, 60, false, {4})}));
  // The last block's final byte hasn't arrived: blocks 1 to 3 are here, and 3 is held back.
  std::vector<media::Sample> samples;
  ASSERT_TRUE(webm::ParseAvailableClusters(segment.data(), segment.size() - 1, Track(), samples));
  ASSERT_EQ(samples.size(), 2u);
  EXPECT_EQ(samples[1].pts, 20);
  EXPECT_EQ(samples[1].duration, 20u);
  EXPECT_EQ(segment[samples[1].offset], 2);
}

TEST(WebmCluster, ReadsNothingFromTheFirstBytes)
{
  const Bytes segment = Cluster(0, SimpleBlock(1, 0, true, {1}));
  std::vector<media::Sample> samples;
  ASSERT_TRUE(webm::ParseAvailableClusters(segment.data(), 3, Track(), samples));
  EXPECT_TRUE(samples.empty());
}

namespace
{
/*! An element of unknown size, as a live stream's Segment and Cluster are. */
Bytes UnknownSizeElement(const Bytes& id, const Bytes& payload)
{
  return Cat({id, {0x01, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF}, payload});
}
} // namespace

TEST(WebmCluster, ReadsALiveSegmentsClusterInsideItsSegment)
{
  // EBML header, then a Segment of unknown size holding Info and a Cluster of unknown size.
  const Bytes cluster = UnknownSizeElement(
      {0x1F, 0x43, 0xB6, 0x75}, Cat({MakeUnsigned(0xE7, 9000), SimpleBlock(1, 0, true, {1}),
                                     SimpleBlock(1, 20, false, {2})}));
  const Bytes segment =
      Cat({MakeElement(0x1A45DFA3, MakeUnsigned(0x4286, 1)),
           UnknownSizeElement(
               {0x18, 0x53, 0x80, 0x67},
               Cat({MakeElement(0x1549A966, MakeUnsigned(0x2AD7B1, 1000000)), cluster}))});
  const auto samples = Parse(segment, Track(20));
  ASSERT_EQ(samples.size(), 2u);
  EXPECT_EQ(samples[0].pts, 9000);
  EXPECT_EQ(segment[samples[0].offset], 1);
  EXPECT_EQ(samples[1].pts, 9020);
}
