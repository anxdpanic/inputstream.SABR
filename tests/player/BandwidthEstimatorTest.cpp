/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "player/BandwidthEstimator.h"

#include <gtest/gtest.h>

using sabr::player::BandwidthEstimator;
using namespace std::chrono_literals;

TEST(PlayerBandwidthEstimator, StartsAtZero)
{
  EXPECT_EQ(BandwidthEstimator().BytesPerSecond(), 0u);
}

TEST(PlayerBandwidthEstimator, TakesTheFirstSampleAsItIs)
{
  BandwidthEstimator estimator;
  estimator.AddSample(1000000, 500ms);
  EXPECT_EQ(estimator.BytesPerSecond(), 2000000u);
}

TEST(PlayerBandwidthEstimator, MovesTowardsNewSamples)
{
  BandwidthEstimator estimator;
  estimator.AddSample(1000000, 1000ms);
  estimator.AddSample(2000000, 1000ms);
  EXPECT_EQ(estimator.BytesPerSecond(), 1300000u);
  for (int i = 0; i < 30; ++i)
    estimator.AddSample(2000000, 1000ms);
  EXPECT_NEAR(static_cast<double>(estimator.BytesPerSecond()), 2000000, 1000);
}

TEST(PlayerBandwidthEstimator, IgnoresTinyAndInstantReplies)
{
  BandwidthEstimator estimator;
  estimator.AddSample(BandwidthEstimator::MIN_BYTES - 1, 1ms);
  estimator.AddSample(1000000, 0ms);
  EXPECT_EQ(estimator.BytesPerSecond(), 0u);
}
