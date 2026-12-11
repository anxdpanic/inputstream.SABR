/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "sabr/FormatState.h"

#include <gtest/gtest.h>

using namespace sabr;

namespace
{
MediaHeader Segment(int32_t number, int64_t startMs, int64_t durationMs)
{
  MediaHeader header;
  header.itag = 140;
  header.sequenceNumber = number;
  header.startMs = startMs;
  header.durationMs = durationMs;
  header.timeRange = {startMs * 48, durationMs * 48, 48000};
  return header;
}

FormatInitializationMetadata Metadata(int64_t endSegment)
{
  FormatInitializationMetadata metadata;
  metadata.endSegmentNumber = endSegment;
  metadata.endTimeMs = endSegment * 10000;
  metadata.mimeType = "audio/mp4";
  return metadata;
}
} // namespace

TEST(SabrFormatState, StartsEmpty)
{
  FormatState state({140, 1, ""});
  EXPECT_TRUE(state.Matches(140));
  EXPECT_FALSE(state.Matches(137));
  EXPECT_FALSE(state.HasMetadata());
  EXPECT_FALSE(state.Initialized());
  EXPECT_FALSE(state.HasBuffered());
  EXPECT_FALSE(state.Finished());
}

TEST(SabrFormatState, ExtendsARunOfSegments)
{
  FormatState state({140, 1, ""});
  ASSERT_TRUE(state.AddSegment(Segment(1, 0, 10000)));
  ASSERT_TRUE(state.AddSegment(Segment(2, 10000, 10000)));
  const BufferedRange range = state.Buffered();
  EXPECT_EQ(range.formatId.itag, 140);
  EXPECT_EQ(range.startSegmentIndex, 1);
  EXPECT_EQ(range.endSegmentIndex, 2);
  EXPECT_EQ(range.startTimeMs, 0);
  EXPECT_EQ(range.durationMs, 20000);
  EXPECT_EQ(range.timeRange.durationTicks, 20000 * 48);
  EXPECT_EQ(state.BufferedEndMs(), 20000);
}

TEST(SabrFormatState, DropsSegmentsItHolds)
{
  FormatState state({140, 1, ""});
  ASSERT_TRUE(state.AddSegment(Segment(1, 0, 10000)));
  ASSERT_TRUE(state.AddSegment(Segment(2, 10000, 10000)));
  EXPECT_FALSE(state.AddSegment(Segment(1, 0, 10000)));
  EXPECT_EQ(state.Buffered().endSegmentIndex, 2);
}

TEST(SabrFormatState, StartsANewRunOnAGap)
{
  FormatState state({140, 1, ""});
  ASSERT_TRUE(state.AddSegment(Segment(1, 0, 10000)));
  ASSERT_TRUE(state.AddSegment(Segment(7, 60000, 10000)));
  EXPECT_EQ(state.Buffered().startSegmentIndex, 7);
  EXPECT_EQ(state.Buffered().startTimeMs, 60000);
  EXPECT_EQ(state.BufferedEndMs(), 70000);
}

TEST(SabrFormatState, ForgetsTheRunAfterASeek)
{
  FormatState state({140, 1, ""});
  ASSERT_TRUE(state.AddSegment(Segment(1, 0, 10000)));
  state.ClearBuffered();
  EXPECT_FALSE(state.HasBuffered());
  EXPECT_TRUE(state.AddSegment(Segment(1, 0, 10000)));
}

TEST(SabrFormatState, FinishesAtTheLastSegment)
{
  FormatState state({140, 1, ""});
  state.SetMetadata(Metadata(2));
  ASSERT_TRUE(state.AddSegment(Segment(1, 0, 10000)));
  EXPECT_FALSE(state.Finished());
  ASSERT_TRUE(state.AddSegment(Segment(2, 10000, 10000)));
  EXPECT_TRUE(state.Finished());
  EXPECT_EQ(state.EndTimeMs(), 20000);
  EXPECT_EQ(state.MimeType(), "audio/mp4");
}

TEST(SabrFormatState, TimesARunFromTimeRangesAlone)
{
  FormatState state({299, 1, ""});
  MediaHeader first;
  first.sequenceNumber = 1;
  first.timeRange = {0, 51712, 15360};
  MediaHeader second;
  second.sequenceNumber = 2;
  second.timeRange = {51712, 66560, 15360};
  ASSERT_TRUE(state.AddSegment(first));
  ASSERT_TRUE(state.AddSegment(second));
  EXPECT_EQ(state.Buffered().startTimeMs, 0);
  EXPECT_EQ(state.BufferedEndMs(), 7700);
}

TEST(SabrFormatState, DoesNotFinishWithoutMetadata)
{
  FormatState state({140, 1, ""});
  ASSERT_TRUE(state.AddSegment(Segment(1, 0, 10000)));
  EXPECT_FALSE(state.Finished());
}

TEST(SabrFormatState, LearnsALiveSegmentsDurationFromTheStarts)
{
  // A live stream's headers carry a start but no duration.
  FormatState state({140, 1, ""});
  MediaHeader header = Segment(1, 0, 0);
  header.timeRange = {0, 0, 48000};
  ASSERT_TRUE(state.AddSegment(header));
  EXPECT_EQ(state.BufferedEndMs(), 0);
  header = Segment(2, 5000, 0);
  header.timeRange = {5000 * 48, 0, 48000};
  ASSERT_TRUE(state.AddSegment(header));
  EXPECT_EQ(state.DurationOf(header), 5000);
  EXPECT_EQ(state.BufferedEndMs(), 10000);
  header = Segment(3, 10000, 0);
  header.timeRange = {10000 * 48, 0, 48000};
  ASSERT_TRUE(state.AddSegment(header));
  EXPECT_EQ(state.BufferedEndMs(), 15000);
}
