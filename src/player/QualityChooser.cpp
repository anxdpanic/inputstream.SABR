/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "QualityChooser.h"

namespace sabr::player
{

namespace
{

// The share of the estimated bandwidth a format's bitrate may use, leaving room for audio and variation.
constexpr double BANDWIDTH_SHARE = 0.8;
constexpr uint64_t BITS_PER_BYTE = 8;
constexpr size_t NONE = static_cast<size_t>(-1);

bool FitsDisplay(const VideoCandidate& candidate, uint32_t maxHeight)
{
  return maxHeight == 0 || candidate.height <= maxHeight;
}

/*! The lowest-bitrate candidate, among those that fit the display when `mustFit`; NONE when none do. */
size_t Lowest(const std::vector<VideoCandidate>& candidates, uint32_t maxHeight, bool mustFit)
{
  size_t best = NONE;
  for (size_t i = 0; i < candidates.size(); ++i)
  {
    const bool allowed = !mustFit || FitsDisplay(candidates[i], maxHeight);
    if (allowed && (best == NONE || candidates[i].bitrate < candidates[best].bitrate))
      best = i;
  }
  return best;
}

/*! The lowest-bitrate candidate that fits the display, or the lowest-bitrate one of all. */
size_t Smallest(const std::vector<VideoCandidate>& candidates, uint32_t maxHeight)
{
  const size_t fitting = Lowest(candidates, maxHeight, true);
  return fitting != NONE ? fitting : Lowest(candidates, maxHeight, false);
}

/*! The highest-bitrate candidate within the budget and the display, or NONE. */
size_t Largest(const std::vector<VideoCandidate>& candidates, uint32_t maxHeight, double budget)
{
  size_t best = NONE;
  for (size_t i = 0; i < candidates.size(); ++i)
  {
    const bool fits = FitsDisplay(candidates[i], maxHeight) && candidates[i].bitrate <= budget;
    if (fits && (best == NONE || candidates[i].bitrate > candidates[best].bitrate))
      best = i;
  }
  return best;
}

/*! The candidate the estimate and display allow, before the up-switch rule. */
size_t Target(const std::vector<VideoCandidate>& candidates, const QualityInputs& inputs)
{
  const double budget =
      static_cast<double>(inputs.bytesPerSecond * BITS_PER_BYTE) * BANDWIDTH_SHARE;
  const size_t largest = Largest(candidates, inputs.maxHeight, budget);
  return largest != NONE ? largest : Smallest(candidates, inputs.maxHeight);
}

} // namespace

size_t ChooseVideo(const std::vector<VideoCandidate>& candidates,
                   size_t current,
                   const QualityInputs& inputs)
{
  if (candidates.empty() || current >= candidates.size())
    return current;
  const bool currentFits = FitsDisplay(candidates[current], inputs.maxHeight);
  if (inputs.bytesPerSecond == 0)
    return currentFits ? current : Smallest(candidates, inputs.maxHeight);
  const size_t target = Target(candidates, inputs);
  const bool up = candidates[target].bitrate > candidates[current].bitrate;
  if (up && currentFits && inputs.bufferedAheadMs < UP_SWITCH_BUFFER_MS)
    return current;
  return target;
}

} // namespace sabr::player
