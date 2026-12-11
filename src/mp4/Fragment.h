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

using media::Sample;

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

/*!
 * \brief Lists the samples of a segment still arriving whose bytes are all here: those of each complete
 *        moof whose data lies within the `available` bytes, in order.
 * \return false when a complete moof is malformed.
 */
bool ParseAvailableFragments(const uint8_t* data,
                             size_t available,
                             const TrackInfo& track,
                             std::vector<Sample>& samples);

} // namespace sabr::mp4
