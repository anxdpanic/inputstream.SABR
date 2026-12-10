/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include "media/Track.h"

#include <cstddef>
#include <cstdint>

namespace sabr::webm
{

/*!
 * \brief Reads the first track of a WebM init segment (the EBML header, then a Segment holding Info,
 *        Tracks and Cues, cut off before the first Cluster).
 *
 * The timescale is ticks per second from Info's TimecodeScale (1000 for the default millisecond ticks).
 * Codecs: V_VP9 (vp9), V_AV1 (av1) and A_OPUS (opus), each with its CodecPrivate as extradata
 * (OpusHead for Opus). DefaultDuration, when given, becomes the default sample duration in ticks, and
 * a video track's Colour its colour description.
 *
 * \return false when there is no Segment with Tracks holding a track, or the timescale isn't a whole
 *         number of ticks per second. A codec this add-on doesn't know comes back with an empty `codec`.
 */
bool ParseInitSegment(const uint8_t* data, size_t size, media::TrackInfo& track);

/*! \brief Whether bytes start with the EBML header's id, which every WebM file does. */
bool IsWebm(const uint8_t* data, size_t size);

} // namespace sabr::webm
