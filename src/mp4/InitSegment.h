/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace sabr::mp4
{

enum class TrackType
{
  UNKNOWN,
  VIDEO,
  AUDIO,
};

/*!
 * \brief What a fragmented MP4 init segment says about its one track.
 *
 * `codec` uses Kodi's codec names ("h264", "av1", "aac", "eac3"), empty when the sample entry isn't one
 * of those. `extraData` is the decoder configuration record (avcC, av1C) or, for AAC, the
 * AudioSpecificConfig, which is what Kodi's decoders take as extradata.
 */
struct TrackInfo
{
  TrackType type = TrackType::UNKNOWN;
  uint32_t trackId = 0;
  uint32_t timescale = 0;
  std::string codec;
  std::vector<uint8_t> extraData;
  uint32_t width = 0;
  uint32_t height = 0;
  uint32_t channels = 0;
  uint32_t sampleRate = 0;
  uint32_t bitsPerSample = 0;
  uint32_t defaultSampleDuration = 0;
  uint32_t defaultSampleSize = 0;
  uint32_t defaultSampleFlags = 0;
};

/*!
 * \brief Reads the first track of an init segment (ftyp, moov, and maybe sidx).
 * \return false when there is no moov with a track, or a box it needs is malformed. A codec this add-on
 *         doesn't know isn't an error: it comes back with an empty `codec`.
 */
bool ParseInitSegment(const uint8_t* data, size_t size, TrackInfo& track);

} // namespace sabr::mp4
