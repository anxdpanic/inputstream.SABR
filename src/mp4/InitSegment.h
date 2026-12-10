/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include "media/Track.h"

#include <cstddef>
#include <cstdint>

namespace sabr::mp4
{

using media::TrackInfo;
using media::TrackType;

/*!
 * \brief Reads the first track of an MP4 init segment (ftyp, moov, and maybe sidx).
 *
 * Codecs: avc1/avc3 (h264, avcC), av01 (av1, av1C), mp4a (aac, the AudioSpecificConfig from
 * esds) and ec-3 (eac3, no extradata). A video sample entry's colr, mdcv and clli boxes give its colour
 * description.
 *
 * \return false when there is no moov with a track, or a box it needs is malformed. A codec this add-on
 *         doesn't know isn't an error: it comes back with an empty `codec`.
 */
bool ParseInitSegment(const uint8_t* data, size_t size, TrackInfo& track);

} // namespace sabr::mp4
