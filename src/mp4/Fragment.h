/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include "InitSegment.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace sabr::mp4
{

/*!
 * \brief One sample (a video frame or a block of audio) in a media segment.
 *
 * Times are in the track's timescale. `offset` and `size` locate the sample's bytes in the segment
 * buffer that was parsed.
 */
struct Sample
{
  int64_t dts = 0;
  int64_t pts = 0;
  uint32_t duration = 0;
  bool keyframe = false;
  size_t offset = 0;
  size_t size = 0;
};

/*!
 * \brief Lists the samples of a media segment (one or more moof + mdat pairs).
 *
 * Reads tfhd, tfdt and trun of each track fragment, falling back to the track's trex defaults. Data
 * offsets count from the moof unless tfhd gives a base data offset.
 *
 * \return false when a box is malformed or a sample lies outside the segment.
 */
bool ParseFragments(const uint8_t* data,
                    size_t size,
                    const TrackInfo& track,
                    std::vector<Sample>& samples);

} // namespace sabr::mp4
