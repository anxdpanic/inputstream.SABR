/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "demux/TrackBuffer.h"
#include "mp4/Mp4Samples.h"
#include "webm/WebmSamples.h"

#include <gtest/gtest.h>

using namespace sabr::demux;
using namespace mp4test;

namespace
{
// The itags of a stream's first format and the one it switches to.
constexpr int32_t OLD = 136;
constexpr int32_t NEW = 247;
} // namespace

TEST(DemuxTrackBuffer, TakesTheTrackFromTheInitSegment)
{
  TrackBuffer buffer(STREAM_AUDIO);
  EXPECT_FALSE(buffer.HasTrack());
  ASSERT_TRUE(buffer.SetInitSegment(OLD, InitSegmentFor("soun", 48000)));
  EXPECT_TRUE(buffer.HasTrack());
  EXPECT_EQ(buffer.Track().codec, "eac3");
  EXPECT_EQ(buffer.Track().timescale, 48000u);
}

TEST(DemuxTrackBuffer, RejectsAMalformedInitSegment)
{
  TrackBuffer buffer(STREAM_AUDIO);
  EXPECT_FALSE(buffer.SetInitSegment(OLD, {1, 2, 3}));
  EXPECT_FALSE(buffer.HasTrack());
}

TEST(DemuxTrackBuffer, QueuesSamplesInMicroseconds)
{
  TrackBuffer buffer(STREAM_VIDEO);
  ASSERT_TRUE(buffer.SetInitSegment(OLD, InitSegmentFor("vide", 90000)));
  ASSERT_TRUE(buffer.AddMediaSegment(OLD, MediaSegmentFor(90000, 3000, 2, 10)));
  EXPECT_EQ(buffer.NextDtsUs(), 1000000);
  EXPECT_EQ(buffer.EndUs(), 1000000 + 2 * 33333);
  const Packet first = buffer.Pop();
  EXPECT_EQ(first.stream, STREAM_VIDEO);
  EXPECT_EQ(first.dtsUs, 1000000);
  EXPECT_EQ(first.ptsUs, 1000000);
  EXPECT_EQ(first.durationUs, 33333);
  EXPECT_TRUE(first.keyframe);
  EXPECT_EQ(first.data, (Bytes{10}));
  const Packet second = buffer.Pop();
  EXPECT_FALSE(second.keyframe);
  EXPECT_EQ(second.data, (Bytes{11}));
  EXPECT_TRUE(buffer.Empty());
  EXPECT_EQ(buffer.EndUs(), 0);
}

TEST(DemuxTrackBuffer, NeedsTheTrackBeforeMedia)
{
  TrackBuffer buffer(STREAM_VIDEO);
  EXPECT_FALSE(buffer.AddMediaSegment(OLD, MediaSegmentFor(0, 3000, 1, 0)));
}

TEST(DemuxTrackBuffer, ClearsPacketsButKeepsTheTrack)
{
  TrackBuffer buffer(STREAM_AUDIO);
  ASSERT_TRUE(buffer.SetInitSegment(OLD, InitSegmentFor("soun", 48000)));
  ASSERT_TRUE(buffer.AddMediaSegment(OLD, MediaSegmentFor(0, 1536, 3, 0)));
  buffer.Clear();
  EXPECT_TRUE(buffer.Empty());
  EXPECT_TRUE(buffer.HasTrack());
}

TEST(DemuxTrackBuffer, ReadsWebmStreams)
{
  TrackBuffer buffer(STREAM_AUDIO);
  ASSERT_TRUE(buffer.SetInitSegment(OLD, webmtest::OpusInitSegment()));
  EXPECT_EQ(buffer.Track().codec, "opus");
  ASSERT_TRUE(buffer.AddMediaSegment(OLD, webmtest::ClusterOf(2000, 3, 20, 5)));
  const Packet first = buffer.Pop();
  EXPECT_EQ(first.dtsUs, 2000000);
  EXPECT_EQ(first.ptsUs, 2000000);
  EXPECT_EQ(first.durationUs, 20000);
  EXPECT_TRUE(first.keyframe);
  EXPECT_EQ(first.data, (Bytes{5}));
  EXPECT_EQ(buffer.EndUs(), 2060000);
}

TEST(DemuxTrackBuffer, ReadsAStreamsSegmentsInItsOwnContainer)
{
  // An MP4 media segment isn't WebM, so a WebM stream refuses it.
  TrackBuffer buffer(STREAM_AUDIO);
  ASSERT_TRUE(buffer.SetInitSegment(OLD, webmtest::OpusInitSegment()));
  EXPECT_FALSE(buffer.AddMediaSegment(OLD, MediaSegmentFor(0, 1536, 1, 0)));
}

TEST(DemuxTrackBuffer, ChangesTrackAtTheNewGenerationsFirstPacket)
{
  TrackBuffer buffer(STREAM_VIDEO);
  ASSERT_TRUE(buffer.SetInitSegment(OLD, InitSegmentFor("vide", 90000)));
  ASSERT_TRUE(buffer.AddMediaSegment(OLD, MediaSegmentFor(0, 90000, 2, 0)));
  // The format changes: a new init segment, then the new format's segment from 2 s.
  ASSERT_TRUE(buffer.SetInitSegment(NEW, InitSegmentFor("vide", 15360)));
  ASSERT_TRUE(buffer.AddMediaSegment(NEW, MediaSegmentFor(2 * 15360, 15360, 1, 9)));
  EXPECT_EQ(buffer.Track().timescale, 90000u);
  EXPECT_EQ(buffer.NextGeneration(), 0u);
  buffer.Pop();
  buffer.Pop();
  EXPECT_EQ(buffer.NextGeneration(), 1u);
  EXPECT_EQ(buffer.Track().timescale, 15360u);
  const Packet next = buffer.Pop();
  EXPECT_EQ(next.generation, 1u);
  EXPECT_EQ(next.dtsUs, 2000000);
  EXPECT_EQ(next.data, (Bytes{9}));
}

TEST(DemuxTrackBuffer, DropsQueuedPacketsTheNewGenerationOverlaps)
{
  TrackBuffer buffer(STREAM_VIDEO);
  ASSERT_TRUE(buffer.SetInitSegment(OLD, InitSegmentFor("vide", 90000)));
  ASSERT_TRUE(buffer.AddMediaSegment(OLD, MediaSegmentFor(0, 90000, 4, 0)));
  ASSERT_TRUE(buffer.SetInitSegment(NEW, InitSegmentFor("vide", 15360)));
  ASSERT_TRUE(buffer.AddMediaSegment(NEW, MediaSegmentFor(2 * 15360, 15360, 2, 9)));
  std::vector<int64_t> times;
  while (!buffer.Empty())
    times.push_back(buffer.Pop().dtsUs);
  EXPECT_EQ(times, (std::vector<int64_t>{0, 1000000, 2000000, 3000000}));
}

TEST(DemuxTrackBuffer, InsertsALateSegmentInTimeOrder)
{
  // The new format's segment for 3 s arrives before the one filling 1 s to 3 s.
  TrackBuffer buffer(STREAM_VIDEO);
  ASSERT_TRUE(buffer.SetInitSegment(OLD, InitSegmentFor("vide", 90000)));
  ASSERT_TRUE(buffer.AddMediaSegment(OLD, MediaSegmentFor(0, 90000, 1, 0)));
  ASSERT_TRUE(buffer.SetInitSegment(NEW, InitSegmentFor("vide", 15360)));
  ASSERT_TRUE(buffer.AddMediaSegment(NEW, MediaSegmentFor(3 * 15360, 15360, 1, 30)));
  ASSERT_TRUE(buffer.AddMediaSegment(NEW, MediaSegmentFor(1 * 15360, 15360, 2, 10)));
  std::vector<int64_t> times;
  while (!buffer.Empty())
    times.push_back(buffer.Pop().dtsUs);
  EXPECT_EQ(times, (std::vector<int64_t>{0, 1000000, 2000000, 3000000}));
}

TEST(DemuxTrackBuffer, DropsASegmentKodiHasMovedPast)
{
  TrackBuffer buffer(STREAM_VIDEO);
  ASSERT_TRUE(buffer.SetInitSegment(OLD, InitSegmentFor("vide", 90000)));
  ASSERT_TRUE(buffer.AddMediaSegment(OLD, MediaSegmentFor(0, 90000, 4, 0)));
  buffer.Pop();
  buffer.Pop();
  // The new format arrives starting at 1 s, behind the packet at 1 s already handed out: the old
  // format's queued packets play on instead.
  ASSERT_TRUE(buffer.SetInitSegment(NEW, InitSegmentFor("vide", 15360)));
  ASSERT_TRUE(buffer.AddMediaSegment(NEW, MediaSegmentFor(1 * 15360, 15360, 3, 9)));
  std::vector<int64_t> times;
  while (!buffer.Empty())
    times.push_back(buffer.Pop().dtsUs);
  EXPECT_EQ(times, (std::vector<int64_t>{2000000, 3000000}));
}

TEST(DemuxTrackBuffer, SkipsPacketsAlreadyQueued)
{
  TrackBuffer buffer(STREAM_VIDEO);
  ASSERT_TRUE(buffer.SetInitSegment(OLD, InitSegmentFor("vide", 90000)));
  ASSERT_TRUE(buffer.AddMediaSegment(OLD, MediaSegmentFor(0, 90000, 2, 0)));
  ASSERT_TRUE(buffer.AddMediaSegment(OLD, MediaSegmentFor(0, 90000, 2, 0)));
  buffer.Pop();
  buffer.Pop();
  EXPECT_TRUE(buffer.Empty());
}

TEST(DemuxTrackBuffer, TakesAnyTimeAgainAfterASeek)
{
  TrackBuffer buffer(STREAM_VIDEO);
  ASSERT_TRUE(buffer.SetInitSegment(OLD, InitSegmentFor("vide", 90000)));
  ASSERT_TRUE(buffer.AddMediaSegment(OLD, MediaSegmentFor(5 * 90000, 90000, 1, 0)));
  buffer.Pop();
  buffer.Clear();
  ASSERT_TRUE(buffer.AddMediaSegment(OLD, MediaSegmentFor(0, 90000, 1, 0)));
  EXPECT_EQ(buffer.Pop().dtsUs, 0);
}

TEST(DemuxTrackBuffer, KeepsTheLatestTrackAfterClearing)
{
  TrackBuffer buffer(STREAM_VIDEO);
  ASSERT_TRUE(buffer.SetInitSegment(OLD, InitSegmentFor("vide", 90000)));
  ASSERT_TRUE(buffer.AddMediaSegment(OLD, MediaSegmentFor(0, 90000, 2, 0)));
  ASSERT_TRUE(buffer.SetInitSegment(NEW, InitSegmentFor("vide", 15360)));
  buffer.Clear();
  EXPECT_EQ(buffer.Track().timescale, 15360u);
}

TEST(DemuxTrackBuffer, NeedsTheSegmentsOwnFormat)
{
  TrackBuffer buffer(STREAM_VIDEO);
  ASSERT_TRUE(buffer.SetInitSegment(OLD, InitSegmentFor("vide", 90000)));
  EXPECT_FALSE(buffer.AddMediaSegment(NEW, MediaSegmentFor(0, 90000, 1, 0)));
}

TEST(DemuxTrackBuffer, TakesTheTrackFromASelfInitializingSegment)
{
  // A live segment: init segment and media segment in one.
  TrackBuffer buffer(STREAM_VIDEO);
  ASSERT_TRUE(buffer.AddMediaSegment(
      OLD, Cat({InitSegmentFor("vide", 90000), MediaSegmentFor(0, 90000, 1, 10)}), 1));
  ASSERT_TRUE(buffer.AddMediaSegment(
      OLD, Cat({InitSegmentFor("vide", 90000), MediaSegmentFor(90000, 90000, 1, 11)}), 2));
  ASSERT_TRUE(buffer.HasTrack());
  EXPECT_EQ(buffer.Track().timescale, 90000u);
  EXPECT_EQ(buffer.Pop().generation, 0u);
  // The second segment's own init segment doesn't start another generation.
  EXPECT_EQ(buffer.Pop().generation, 0u);
}

TEST(DemuxTrackBuffer, SwitchesContainerAndReadsALateSegmentOfTheOldOne)
{
  // MP4 audio switches to WebM; the MP4 segment for 1 s arrives after the WebM init segment.
  TrackBuffer buffer(STREAM_AUDIO);
  ASSERT_TRUE(buffer.SetInitSegment(OLD, InitSegmentFor("soun", 48000)));
  ASSERT_TRUE(buffer.AddMediaSegment(OLD, MediaSegmentFor(0, 48000, 1, 0)));
  ASSERT_TRUE(buffer.SetInitSegment(NEW, webmtest::OpusInitSegment()));
  ASSERT_TRUE(buffer.AddMediaSegment(NEW, webmtest::ClusterOf(2000, 1, 20, 5)));
  ASSERT_TRUE(buffer.AddMediaSegment(OLD, MediaSegmentFor(48000, 48000, 1, 1)));
  EXPECT_EQ(buffer.Track().codec, "eac3");
  EXPECT_EQ(buffer.Pop().dtsUs, 0);
  EXPECT_EQ(buffer.Pop().dtsUs, 1000000);
  EXPECT_EQ(buffer.Track().codec, "opus");
  EXPECT_EQ(buffer.Pop().dtsUs, 2000000);
}

TEST(DemuxTrackBuffer, DropsAnOldSegmentWhereTheNewFormatIsQueued)
{
  TrackBuffer buffer(STREAM_VIDEO);
  ASSERT_TRUE(buffer.SetInitSegment(OLD, InitSegmentFor("vide", 90000)));
  ASSERT_TRUE(buffer.AddMediaSegment(OLD, MediaSegmentFor(0, 90000, 1, 0)));
  ASSERT_TRUE(buffer.SetInitSegment(NEW, InitSegmentFor("vide", 15360)));
  ASSERT_TRUE(buffer.AddMediaSegment(NEW, MediaSegmentFor(1 * 15360, 15360, 2, 9)));
  ASSERT_TRUE(buffer.AddMediaSegment(OLD, MediaSegmentFor(90000, 90000, 2, 1)));
  std::vector<uint32_t> generations;
  while (!buffer.Empty())
    generations.push_back(buffer.Pop().generation);
  EXPECT_EQ(generations, (std::vector<uint32_t>{0, 1, 1}));
}

TEST(DemuxTrackBuffer, QueuesASegmentsSamplesAsTheyArrive)
{
  TrackBuffer buffer(STREAM_VIDEO);
  ASSERT_TRUE(buffer.SetInitSegment(OLD, InitSegmentFor("vide", 90000)));
  const Bytes segment = MediaSegmentFor(0, 90000, 3, 10);
  // The first sample's byte is here; the other two aren't.
  ASSERT_TRUE(buffer.AddPartOfSegment(OLD, 1, Bytes(segment.begin(), segment.end() - 2)));
  ASSERT_FALSE(buffer.Empty());
  EXPECT_EQ(buffer.Pop().data, (Bytes{10}));
  EXPECT_TRUE(buffer.Empty());
  ASSERT_TRUE(buffer.AddPartOfSegment(OLD, 1, Bytes(segment.begin(), segment.end() - 1)));
  ASSERT_TRUE(buffer.AddMediaSegment(OLD, segment, 1));
  std::vector<int64_t> times;
  while (!buffer.Empty())
    times.push_back(buffer.Pop().dtsUs);
  EXPECT_EQ(times, (std::vector<int64_t>{1000000, 2000000}));
}

TEST(DemuxTrackBuffer, KeepsDroppingASegmentDroppedOnItsFirstPart)
{
  TrackBuffer buffer(STREAM_VIDEO);
  ASSERT_TRUE(buffer.SetInitSegment(OLD, InitSegmentFor("vide", 90000)));
  ASSERT_TRUE(buffer.AddMediaSegment(OLD, MediaSegmentFor(0, 90000, 2, 0), 1));
  buffer.Pop();
  buffer.Pop();
  // A segment starting before the last packet handed out is dropped, its later parts too.
  const Bytes late = MediaSegmentFor(0, 90000, 3, 20);
  ASSERT_TRUE(buffer.AddPartOfSegment(OLD, 7, Bytes(late.begin(), late.end() - 2)));
  ASSERT_TRUE(buffer.AddMediaSegment(OLD, late, 7));
  EXPECT_TRUE(buffer.Empty());
}

TEST(DemuxTrackBuffer, ForgetsPartsOnClear)
{
  TrackBuffer buffer(STREAM_VIDEO);
  ASSERT_TRUE(buffer.SetInitSegment(OLD, InitSegmentFor("vide", 90000)));
  const Bytes segment = MediaSegmentFor(0, 90000, 2, 10);
  ASSERT_TRUE(buffer.AddPartOfSegment(OLD, 1, Bytes(segment.begin(), segment.end() - 1)));
  buffer.Clear();
  ASSERT_TRUE(buffer.AddMediaSegment(OLD, segment, 1));
  EXPECT_EQ(buffer.Pop().data, (Bytes{10}));
}

TEST(DemuxTrackBuffer, StartsANewGenerationForAFormatPlayedAgain)
{
  // A live stream switches to NEW and back to OLD: no init segment comes for OLD the second time.
  TrackBuffer buffer(STREAM_VIDEO);
  ASSERT_TRUE(buffer.SetInitSegment(OLD, InitSegmentFor("vide", 90000)));
  ASSERT_TRUE(buffer.AddMediaSegment(OLD, MediaSegmentFor(0, 90000, 1, 0), 1));
  ASSERT_TRUE(buffer.SetInitSegment(NEW, InitSegmentFor("vide", 15360)));
  ASSERT_TRUE(buffer.AddMediaSegment(NEW, MediaSegmentFor(1 * 15360, 15360, 1, 1), 2));
  ASSERT_TRUE(buffer.AddMediaSegment(OLD, MediaSegmentFor(2 * 90000, 90000, 1, 2), 3));
  std::vector<uint32_t> generations;
  std::vector<uint32_t> timescales;
  while (!buffer.Empty())
  {
    timescales.push_back(buffer.Track().timescale);
    generations.push_back(buffer.Pop().generation);
  }
  EXPECT_EQ(generations, (std::vector<uint32_t>{0, 1, 2}));
  EXPECT_EQ(timescales, (std::vector<uint32_t>{90000, 15360, 90000}));
}
