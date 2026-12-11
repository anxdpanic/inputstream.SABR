/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "Mp4Builder.h"
#include "Mp4Samples.h"
#include "mp4/Fragment.h"

#include <gtest/gtest.h>

using namespace sabr::mp4;
using namespace mp4test;

namespace
{

constexpr uint32_t DEFAULT_BASE_IS_MOOF = 0x020000;
constexpr uint32_t NON_SYNC = 0x00010000;

Bytes Tfhd(uint32_t flags, const Bytes& fields)
{
  return MakeFullBox("tfhd", 0, flags | DEFAULT_BASE_IS_MOOF, Cat({U32(1), fields}));
}

Bytes Tfdt(uint64_t time)
{
  return MakeFullBox("tfdt", 1, 0, U64(time));
}

/*! A moof + mdat pair whose trun data offset points at the mdat payload. */
Bytes Fragment(const Bytes& tfhd,
               const Bytes& tfdt,
               uint8_t trunVersion,
               uint32_t trunFlags,
               uint32_t count,
               const Bytes& entries,
               const Bytes& mdatPayload)
{
  // The data offset depends on the moof's size, which doesn't depend on the offset's value.
  auto build = [&](uint32_t dataOffset)
  {
    const Bytes trun = MakeFullBox("trun", trunVersion, trunFlags | 0x000001,
                                   Cat({U32(count), U32(dataOffset), entries}));
    return MakeBox(
        "moof", Cat({MakeFullBox("mfhd", 0, 0, U32(1)), MakeBox("traf", Cat({tfhd, tfdt, trun}))}));
  };
  const Bytes moof = build(static_cast<uint32_t>(build(0).size() + 8));
  return Cat({moof, MakeBox("mdat", mdatPayload)});
}

} // namespace

TEST(Mp4Fragment, ReadsVideoSamples)
{
  // Flags: duration, size, composition offset; first sample flags mark only the first as a sync sample.
  const Bytes entries = Cat({U32(512), U32(3), U32(1024), U32(512), U32(2), U32(0)});
  const Bytes segment =
      Fragment(Tfhd(0x20, U32(NON_SYNC)), Tfdt(90000), 0, 0x000004 | 0x100 | 0x200 | 0x800, 2,
               Cat({U32(0), entries}), {1, 2, 3, 4, 5});
  TrackInfo track;
  std::vector<Sample> samples;
  ASSERT_TRUE(ParseFragments(segment.data(), segment.size(), track, samples));
  ASSERT_EQ(samples.size(), 2u);
  EXPECT_EQ(samples[0].dts, 90000);
  EXPECT_EQ(samples[0].pts, 91024);
  EXPECT_EQ(samples[0].duration, 512u);
  EXPECT_TRUE(samples[0].keyframe);
  EXPECT_EQ(samples[0].size, 3u);
  EXPECT_EQ(segment[samples[0].offset], 1);
  EXPECT_EQ(samples[1].dts, 90512);
  EXPECT_EQ(samples[1].pts, 90512);
  EXPECT_FALSE(samples[1].keyframe);
  EXPECT_EQ(segment[samples[1].offset], 4);
}

TEST(Mp4Fragment, ReadsNegativeCompositionOffsets)
{
  const Bytes entries = U32(static_cast<uint32_t>(-100));
  const Bytes segment =
      Fragment(Tfhd(0x08 | 0x10, Cat({U32(512), U32(1)})), Tfdt(1000), 1, 0x800, 1, entries, {9});
  TrackInfo track;
  std::vector<Sample> samples;
  ASSERT_TRUE(ParseFragments(segment.data(), segment.size(), track, samples));
  ASSERT_EQ(samples.size(), 1u);
  EXPECT_EQ(samples[0].pts, 900);
}

TEST(Mp4Fragment, FallsBackToTrackDefaults)
{
  const Bytes segment = Fragment(Tfhd(0, {}), Tfdt(0), 0, 0, 3, {}, {1, 2, 3, 4, 5, 6});
  TrackInfo track;
  track.defaultSampleDuration = 1024;
  track.defaultSampleSize = 2;
  std::vector<Sample> samples;
  ASSERT_TRUE(ParseFragments(segment.data(), segment.size(), track, samples));
  ASSERT_EQ(samples.size(), 3u);
  EXPECT_EQ(samples[2].dts, 2048);
  EXPECT_EQ(samples[2].size, 2u);
  EXPECT_TRUE(samples[2].keyframe);
  EXPECT_EQ(segment[samples[2].offset], 5);
}

TEST(Mp4Fragment, ReadsConsecutiveFragments)
{
  const Bytes first =
      Fragment(Tfhd(0x08 | 0x10, Cat({U32(100), U32(1)})), Tfdt(0), 0, 0, 2, {}, {1, 2});
  const Bytes second =
      Fragment(Tfhd(0x08 | 0x10, Cat({U32(100), U32(1)})), Tfdt(200), 0, 0, 1, {}, {3});
  const Bytes segment = Cat({MakeBox("sidx", Zeros(12)), first, second});
  TrackInfo track;
  std::vector<Sample> samples;
  ASSERT_TRUE(ParseFragments(segment.data(), segment.size(), track, samples));
  ASSERT_EQ(samples.size(), 3u);
  EXPECT_EQ(samples[2].dts, 200);
  EXPECT_EQ(segment[samples[2].offset], 3);
}

TEST(Mp4Fragment, FailsOnSamplePastTheSegment)
{
  const Bytes segment =
      Fragment(Tfhd(0x08 | 0x10, Cat({U32(100), U32(50)})), Tfdt(0), 0, 0, 1, {}, {1, 2});
  TrackInfo track;
  std::vector<Sample> samples;
  EXPECT_FALSE(ParseFragments(segment.data(), segment.size(), track, samples));
}

TEST(Mp4Fragment, FailsOnTruncatedTrun)
{
  const Bytes segment = Fragment(Tfhd(0, {}), Tfdt(0), 0, 0x100, 2, U32(1), {});
  TrackInfo track;
  std::vector<Sample> samples;
  EXPECT_FALSE(ParseFragments(segment.data(), segment.size(), track, samples));
}

TEST(Mp4Fragment, ReadsNothingFromASegmentWithoutMoof)
{
  const Bytes segment = MakeBox("mdat", {1, 2, 3});
  TrackInfo track;
  std::vector<Sample> samples;
  ASSERT_TRUE(ParseFragments(segment.data(), segment.size(), track, samples));
  EXPECT_TRUE(samples.empty());
}

TEST(Mp4Fragment, ReadsTheSamplesThatHaveArrived)
{
  // Three one-byte samples; the mdat's last byte (the third sample) hasn't arrived.
  const Bytes segment = MediaSegmentFor(9000, 3000, 3, 10);
  TrackInfo track;
  std::vector<Sample> samples;
  ASSERT_TRUE(ParseAvailableFragments(segment.data(), segment.size() - 1, track, samples));
  ASSERT_EQ(samples.size(), 2u);
  EXPECT_EQ(samples[0].dts, 9000);
  EXPECT_EQ(segment[samples[1].offset], 11);
}

TEST(Mp4Fragment, ReadsNothingBeforeTheMoofHasArrived)
{
  const Bytes segment = MediaSegmentFor(0, 3000, 3, 10);
  TrackInfo track;
  std::vector<Sample> samples;
  ASSERT_TRUE(ParseAvailableFragments(segment.data(), 20, track, samples));
  EXPECT_TRUE(samples.empty());
  ASSERT_TRUE(ParseAvailableFragments(segment.data(), 3, track, samples));
  EXPECT_TRUE(samples.empty());
}

TEST(Mp4Fragment, ReadsAWholeSegmentAsParseFragmentsDoes)
{
  const Bytes segment = MediaSegmentFor(0, 3000, 3, 10);
  TrackInfo track;
  std::vector<Sample> available;
  std::vector<Sample> whole;
  ASSERT_TRUE(ParseAvailableFragments(segment.data(), segment.size(), track, available));
  ASSERT_TRUE(ParseFragments(segment.data(), segment.size(), track, whole));
  ASSERT_EQ(available.size(), whole.size());
  EXPECT_EQ(available[2].offset, whole[2].offset);
}
