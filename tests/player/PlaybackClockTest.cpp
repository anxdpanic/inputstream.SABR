/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "player/PlaybackClock.h"

#include <gtest/gtest.h>

using sabr::player::PlaybackClock;
using namespace std::chrono_literals;

namespace
{
const PlaybackClock::Clock::time_point T0{};
constexpr int64_t AHEAD = PlaybackClock::MAX_AHEAD_MS;
} // namespace

TEST(PlayerPlaybackClock, HandsAnythingBeforeTheFirstPacket)
{
  PlaybackClock clock;
  EXPECT_TRUE(clock.MayHand(10 * 60 * 1000, T0));
}

TEST(PlayerPlaybackClock, HandsUpToTheLimitAheadOfTheClock)
{
  PlaybackClock clock;
  clock.Handed(5000, T0);
  EXPECT_TRUE(clock.MayHand(5000 + AHEAD, T0));
  EXPECT_FALSE(clock.MayHand(5000 + AHEAD + 1, T0));
  EXPECT_TRUE(clock.MayHand(5000 + AHEAD + 10000, T0 + 10s));
  EXPECT_FALSE(clock.MayHand(5000 + AHEAD + 10001, T0 + 10s));
}

TEST(PlayerPlaybackClock, StartsAtTheFirstPacketOnly)
{
  PlaybackClock clock;
  clock.Handed(0, T0);
  clock.Handed(20000, T0 + 1s);
  EXPECT_EQ(clock.PositionMs(T0 + 2s), 2000);
}

TEST(PlayerPlaybackClock, StandsStillWhilePaused)
{
  PlaybackClock clock;
  clock.Handed(0, T0);
  clock.SetSpeed(0, T0 + 4s);
  EXPECT_EQ(clock.PositionMs(T0 + 60s), 4000);
  EXPECT_FALSE(clock.MayHand(4000 + AHEAD + 1, T0 + 60s));
  clock.SetSpeed(1000, T0 + 60s);
  EXPECT_EQ(clock.PositionMs(T0 + 61s), 5000);
}

TEST(PlayerPlaybackClock, FollowsOtherSpeeds)
{
  PlaybackClock clock;
  clock.Handed(0, T0);
  clock.SetSpeed(2000, T0);
  EXPECT_EQ(clock.PositionMs(T0 + 3s), 6000);
}

TEST(PlayerPlaybackClock, StartsAgainAfterAReset)
{
  PlaybackClock clock;
  clock.Handed(0, T0);
  clock.Reset();
  EXPECT_TRUE(clock.MayHand(600000, T0 + 1s));
  clock.Handed(600000, T0 + 1s);
  EXPECT_EQ(clock.PositionMs(T0 + 3s), 602000);
  EXPECT_FALSE(clock.MayHand(602000 + AHEAD + 1, T0 + 3s));
}

TEST(PlayerPlaybackClock, KeepsItsSpeedAcrossAReset)
{
  PlaybackClock clock;
  clock.SetSpeed(0, T0);
  clock.Handed(1000, T0);
  EXPECT_EQ(clock.PositionMs(T0 + 10s), 1000);
}
