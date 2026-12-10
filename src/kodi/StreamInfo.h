/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include "media/Track.h"
#include "sabr/Properties.h"

#include <kodi/addon-instance/Inputstream.h>

namespace sabr
{

/*!
 * \brief Describes a track to Kodi: codec, profile, extradata, and for video the picture size and colour
 *        (with HDR metadata), for audio the channels, rate and sample bits.
 */
void DescribeTrack(const media::TrackInfo& track, kodi::addon::InputstreamInfo& info);

/*! \brief Adds an audio track's language, name and flags (default, original, dubbed) to its stream. */
void DescribeAudioTrack(const AudioTrack& track, kodi::addon::InputstreamInfo& info);

/*! \brief Kodi's profile for a codec's own profile number; CodecProfileUnknown when there isn't one. */
STREAMCODEC_PROFILE KodiProfile(const std::string& codec, int profile);

} // namespace sabr
