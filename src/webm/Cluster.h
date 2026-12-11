/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include "media/Track.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace sabr::webm
{

/*!
 * \brief Lists the samples of a WebM media segment (one or more Clusters, as SABR sends them).
 *
 * Each SimpleBlock, or Block in a BlockGroup, of the track becomes a sample at its Cluster's Timecode
 * plus its own relative time; WebM times are presentation times, so decode time is the same. A
 * SimpleBlock's keyframe flag, or a BlockGroup without a ReferenceBlock, marks a sync sample. A sample's
 * duration is its BlockDuration, else the time to the next sample, else the track's default, else the
 * previous sample's duration.
 *
 * \return false when an element or block header is malformed, a block is cut off, or a block uses
 *         lacing (several frames in one block), which YouTube doesn't send.
 */
bool ParseClusters(const uint8_t* data,
                   size_t size,
                   const media::TrackInfo& track,
                   std::vector<media::Sample>& samples);

/*!
 * \brief Lists the blocks of a segment still arriving that are all here, but the last of them: its
 *        duration may come from the block after it.
 * \return false when a complete block is malformed.
 */
bool ParseAvailableClusters(const uint8_t* data,
                            size_t available,
                            const media::TrackInfo& track,
                            std::vector<media::Sample>& samples);

} // namespace sabr::webm
