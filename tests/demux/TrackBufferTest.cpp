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

TEST(DemuxTrackBuffer, TakesTheTrackFromTheInitSegment)
{
  TrackBuffer buffer(STREAM_AUDIO);
  EXPECT_FALSE(buffer.HasTrack());
  ASSERT_TRUE(buffer.SetInitSegment(InitSegmentFor("soun", 48000)));
  EXPECT_TRUE(buffer.HasTrack());
  EXPECT_EQ(buffer.Track().codec, "eac3");
  EXPECT_EQ(buffer.Track().timescale, 48000u);
}

TEST(DemuxTrackBuffer, RejectsAMalformedInitSegment)
{
  TrackBuffer buffer(STREAM_AUDIO);
  EXPECT_FALSE(buffer.SetInitSegment({1, 2, 3}));
  EXPECT_FALSE(buffer.HasTrack());
}

TEST(DemuxTrackBuffer, QueuesSamplesInMicroseconds)
{
  TrackBuffer buffer(STREAM_VIDEO);
  ASSERT_TRUE(buffer.SetInitSegment(InitSegmentFor("vide", 90000)));
  ASSERT_TRUE(buffer.AddMediaSegment(MediaSegmentFor(90000, 3000, 2, 10)));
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
  EXPECT_FALSE(buffer.AddMediaSegment(MediaSegmentFor(0, 3000, 1, 0)));
}

TEST(DemuxTrackBuffer, ClearsPacketsButKeepsTheTrack)
{
  TrackBuffer buffer(STREAM_AUDIO);
  ASSERT_TRUE(buffer.SetInitSegment(InitSegmentFor("soun", 48000)));
  ASSERT_TRUE(buffer.AddMediaSegment(MediaSegmentFor(0, 1536, 3, 0)));
  buffer.Clear();
  EXPECT_TRUE(buffer.Empty());
  EXPECT_TRUE(buffer.HasTrack());
}

TEST(DemuxTrackBuffer, ReadsWebmStreams)
{
  TrackBuffer buffer(STREAM_AUDIO);
  ASSERT_TRUE(buffer.SetInitSegment(webmtest::OpusInitSegment()));
  EXPECT_EQ(buffer.Track().codec, "opus");
  ASSERT_TRUE(buffer.AddMediaSegment(webmtest::ClusterOf(2000, 3, 20, 5)));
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
  ASSERT_TRUE(buffer.SetInitSegment(webmtest::OpusInitSegment()));
  EXPECT_FALSE(buffer.AddMediaSegment(MediaSegmentFor(0, 1536, 1, 0)));
}

TEST(DemuxTrackBuffer, ChangesTrackAtTheNewGenerationsFirstPacket)
{
  TrackBuffer buffer(STREAM_VIDEO);
  ASSERT_TRUE(buffer.SetInitSegment(InitSegmentFor("vide", 90000)));
  ASSERT_TRUE(buffer.AddMediaSegment(MediaSegmentFor(0, 90000, 2, 0)));
  // The format changes: a new init segment, then the new format's segment from 2 s.
  ASSERT_TRUE(buffer.SetInitSegment(InitSegmentFor("vide", 15360)));
  ASSERT_TRUE(buffer.AddMediaSegment(MediaSegmentFor(2 * 15360, 15360, 1, 9)));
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
  ASSERT_TRUE(buffer.SetInitSegment(InitSegmentFor("vide", 90000)));
  ASSERT_TRUE(buffer.AddMediaSegment(MediaSegmentFor(0, 90000, 4, 0)));
  ASSERT_TRUE(buffer.SetInitSegment(InitSegmentFor("vide", 15360)));
  ASSERT_TRUE(buffer.AddMediaSegment(MediaSegmentFor(2 * 15360, 15360, 2, 9)));
  std::vector<int64_t> times;
  while (!buffer.Empty())
    times.push_back(buffer.Pop().dtsUs);
  EXPECT_EQ(times, (std::vector<int64_t>{0, 1000000, 2000000, 3000000}));
}

TEST(DemuxTrackBuffer, KeepsTheLatestTrackAfterClearing)
{
  TrackBuffer buffer(STREAM_VIDEO);
  ASSERT_TRUE(buffer.SetInitSegment(InitSegmentFor("vide", 90000)));
  ASSERT_TRUE(buffer.AddMediaSegment(MediaSegmentFor(0, 90000, 2, 0)));
  ASSERT_TRUE(buffer.SetInitSegment(InitSegmentFor("vide", 15360)));
  buffer.Clear();
  EXPECT_EQ(buffer.Track().timescale, 15360u);
}
