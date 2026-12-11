/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "sabr/StreamFormats.h"

#include <gtest/gtest.h>

using namespace sabr;

namespace
{
const FormatId OLD{136, 1, ""};
const FormatId NEW{135, 2, ""};
const FormatId OTHER{134, 3, ""};

/*! A stream playing OLD, initialized and held from 0 to 10 s. */
StreamFormats Playing()
{
  StreamFormats stream(OLD);
  stream.Current().MarkInitialized();
  MediaHeader header;
  header.itag = OLD.itag;
  header.sequenceNumber = 1;
  header.startMs = 0;
  header.durationMs = 10000;
  header.timeRange = {0, 10000, 1000};
  stream.Current().AddSegment(header);
  return stream;
}
} // namespace

TEST(SabrStreamFormats, SwitchesFromWhereTheOldFormatIsHeld)
{
  StreamFormats stream = Playing();
  stream.SwitchTo(NEW, 3000);
  EXPECT_EQ(stream.Current().Id(), NEW);
  EXPECT_TRUE(stream.Switching());
  EXPECT_EQ(stream.SwitchStartMs(), 10000);
  std::vector<FormatId> initialized;
  stream.AddInitializedFormats(initialized);
  EXPECT_EQ(initialized, (std::vector<FormatId>{OLD}));
}

TEST(SabrStreamFormats, TakesBackTheOldFormatAsItWas)
{
  StreamFormats stream = Playing();
  stream.SwitchTo(NEW, 3000);
  stream.SwitchTo(OLD, 3000);
  EXPECT_EQ(stream.Current().Id(), OLD);
  EXPECT_FALSE(stream.Switching());
  EXPECT_TRUE(stream.Current().Initialized());
  EXPECT_EQ(stream.HeldEndMs(), 10000);
  std::vector<BufferedRange> ranges;
  stream.AddBufferedRanges(ranges);
  EXPECT_EQ(ranges.size(), 1u);
}

TEST(SabrStreamFormats, KeepsTheOldFormatWhenTheNewOneIsReplacedBeforeArriving)
{
  StreamFormats stream = Playing();
  stream.SwitchTo(NEW, 3000);
  stream.SwitchTo(OTHER, 3000);
  EXPECT_EQ(stream.Current().Id(), OTHER);
  EXPECT_EQ(stream.SwitchStartMs(), 10000);
  std::vector<FormatId> initialized;
  stream.AddInitializedFormats(initialized);
  EXPECT_EQ(initialized, (std::vector<FormatId>{OLD}));
}

TEST(SabrStreamFormats, KeepsALiveFormatBeingSwitchedAway)
{
  // A live stream's format holds segments without an init segment.
  StreamFormats stream(OLD);
  MediaHeader header;
  header.itag = OLD.itag;
  header.sequenceNumber = 3059239;
  header.startMs = 5000;
  header.durationMs = 5000;
  header.timeRange = {5000, 5000, 1000};
  stream.Current().AddSegment(header);
  stream.SwitchTo(NEW, 3000);
  EXPECT_TRUE(stream.Switching());
  EXPECT_EQ(stream.SwitchStartMs(), 10000);
  std::vector<BufferedRange> ranges;
  stream.AddBufferedRanges(ranges);
  ASSERT_EQ(ranges.size(), 1u);
  EXPECT_EQ(ranges[0].formatId, OLD);
  std::vector<FormatId> initialized;
  stream.AddInitializedFormats(initialized);
  EXPECT_TRUE(initialized.empty());
}
