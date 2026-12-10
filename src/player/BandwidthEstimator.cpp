/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "BandwidthEstimator.h"

namespace sabr::player
{

namespace
{
// How much each new reply counts against the estimate so far.
constexpr double WEIGHT = 0.3;
constexpr double MICROSECONDS = 1e6;
} // namespace

void BandwidthEstimator::AddSample(uint64_t bytes, std::chrono::microseconds elapsed)
{
  if (bytes < MIN_BYTES || elapsed.count() <= 0)
    return;
  const double speed =
      static_cast<double>(bytes) * MICROSECONDS / static_cast<double>(elapsed.count());
  m_estimate = m_hasSample ? m_estimate + WEIGHT * (speed - m_estimate) : speed;
  m_hasSample = true;
}

} // namespace sabr::player
