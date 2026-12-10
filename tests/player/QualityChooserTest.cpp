/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "player/QualityChooser.h"

#include <gtest/gtest.h>

using namespace sabr;
using namespace sabr::player;

namespace
{

// 480p at 1 Mbit/s, 720p at 2.5, 1080p at 5, 2160p at 20.
const std::vector<VideoCandidate> LADDER{
    {{135, 1, ""}, 1000000, 854, 480},
    {{136, 1, ""}, 2500000, 1280, 720},
    {{137, 1, ""}, 5000000, 1920, 1080},
    {{313, 1, ""}, 20000000, 3840, 2160},
};

QualityInputs Inputs(double megabitsPerSecond, uint32_t maxHeight, int64_t bufferedAheadMs)
{
  QualityInputs inputs;
  inputs.bytesPerSecond = static_cast<uint64_t>(megabitsPerSecond * 1000000 / 8);
  inputs.maxHeight = maxHeight;
  inputs.bufferedAheadMs = bufferedAheadMs;
  return inputs;
}

} // namespace

TEST(PlayerQualityChooser, PicksTheBestFormatTheBandwidthCarries)
{
  // 80 % of 8 Mbit/s is 6.4: 1080p fits, 2160p doesn't.
  EXPECT_EQ(ChooseVideo(LADDER, 0, Inputs(8, 0, 30000)), 2u);
  EXPECT_EQ(ChooseVideo(LADDER, 0, Inputs(100, 0, 30000)), 3u);
}

TEST(PlayerQualityChooser, KeepsToTheDisplaysHeight)
{
  EXPECT_EQ(ChooseVideo(LADDER, 0, Inputs(100, 1080, 30000)), 2u);
  EXPECT_EQ(ChooseVideo(LADDER, 0, Inputs(100, 720, 30000)), 1u);
}

TEST(PlayerQualityChooser, SwitchesDownAtOnce)
{
  EXPECT_EQ(ChooseVideo(LADDER, 3, Inputs(4, 0, 0)), 1u);
}

TEST(PlayerQualityChooser, SwitchesUpOnlyWithEnoughBuffered)
{
  EXPECT_EQ(ChooseVideo(LADDER, 1, Inputs(100, 0, UP_SWITCH_BUFFER_MS - 1)), 1u);
  EXPECT_EQ(ChooseVideo(LADDER, 1, Inputs(100, 0, UP_SWITCH_BUFFER_MS)), 3u);
}

TEST(PlayerQualityChooser, FallsBackToTheLowestBitrate)
{
  EXPECT_EQ(ChooseVideo(LADDER, 2, Inputs(0.5, 0, 0)), 0u);
}

TEST(PlayerQualityChooser, StaysWithoutAnEstimate)
{
  EXPECT_EQ(ChooseVideo(LADDER, 2, Inputs(0, 0, 0)), 2u);
}

TEST(PlayerQualityChooser, LeavesAFormatTallerThanTheDisplayEvenWithoutAnEstimate)
{
  EXPECT_EQ(ChooseVideo(LADDER, 3, Inputs(0, 1080, 0)), 0u);
}

TEST(PlayerQualityChooser, PicksTheSmallestWhenNothingFitsTheDisplay)
{
  EXPECT_EQ(ChooseVideo(LADDER, 3, Inputs(100, 240, 30000)), 0u);
}

TEST(PlayerQualityChooser, KeepsTheIndexWithoutCandidates)
{
  EXPECT_EQ(ChooseVideo({}, 0, Inputs(100, 0, 0)), 0u);
}

namespace
{
// H.264 and VP9 formats together: at one height VP9 needs less.
const std::vector<VideoCandidate> MIXED{
    {{136, 1, ""}, 2500000, 1280, 720},  {{247, 1, ""}, 1500000, 1280, 720},
    {{137, 1, ""}, 5000000, 1920, 1080}, {{248, 1, ""}, 3000000, 1920, 1080},
    {{271, 1, ""}, 9000000, 2560, 1440},
};
} // namespace

TEST(PlayerQualityChooser, PicksTheCheapestOfTheTallestThatFits)
{
  // 80 % of 8 Mbit/s is 6.4: both 1080p formats fit, VP9's for less; 1440p doesn't.
  EXPECT_EQ(ChooseVideo(MIXED, 0, Inputs(8, 0, 30000)), 3u);
  // 80 % of 5 is 4: only VP9's 1080p fits.
  EXPECT_EQ(ChooseVideo(MIXED, 0, Inputs(5, 0, 30000)), 3u);
}

TEST(PlayerQualityChooser, StaysWithAFormatAsTallThatFits)
{
  EXPECT_EQ(ChooseVideo(MIXED, 2, Inputs(8, 0, 30000)), 2u);
}

TEST(PlayerQualityChooser, MovesAtOnceToAsTallACheaperFormat)
{
  EXPECT_EQ(ChooseVideo(MIXED, 2, Inputs(5, 0, 0)), 3u);
}
