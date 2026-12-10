/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include "sabr/Properties.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace sabr::player
{

/*! \brief What the quality choice goes by. */
struct QualityInputs
{
  /*! The bandwidth estimate; 0 while there isn't one yet. */
  uint64_t bytesPerSecond = 0;
  /*! The display's height; 0 when Kodi hasn't said. */
  uint32_t maxHeight = 0;
  /*! How far past the player time the video is held. */
  int64_t bufferedAheadMs = 0;
};

/*!
 * \brief Picks the video format to play next, as an index into `candidates`.
 *
 * The pick is the tallest candidate that fits 80 % of the bandwidth estimate and the display's height,
 * and of several that tall, the lowest bitrate: candidates can be of different codecs, and at one height
 * the more efficient codec needs less. The current format stays when it is that tall and fits. When none
 * fits, the pick is the lowest-bitrate one that fits the display. Switching down happens at once;
 * switching up only with at least UP_SWITCH_BUFFER_MS held, so a short burst of speed doesn't cause a
 * switch the buffer can't carry. Without an estimate the current format stays, unless it's taller than the
 * display.
 *
 * \param current The index of the format playing now.
 */
size_t ChooseVideo(const std::vector<VideoCandidate>& candidates,
                   size_t current,
                   const QualityInputs& inputs);

/*!
 * \brief Picks the audio format to play next among one track's formats, as an index into `formats`.
 *
 * The pick is the highest bitrate within 20 % of the bandwidth estimate (what video leaves), or when none
 * fits, the lowest. Formats without a bitrate aren't chosen, and when the playing one has none it stays.
 * Switching down happens at once, up only with at least UP_SWITCH_BUFFER_MS held; without an estimate
 * the current format stays.
 *
 * \param current The index of the format playing now.
 */
size_t ChooseAudio(const std::vector<AudioTrack>& formats,
                   size_t current,
                   const QualityInputs& inputs);

constexpr int64_t UP_SWITCH_BUFFER_MS = 10000;

} // namespace sabr::player
