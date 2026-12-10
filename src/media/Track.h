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

/*!
 * \file
 * \brief What a container parser reports about a stream and its samples, whatever the container.
 */

namespace sabr::media
{

enum class TrackType
{
  UNKNOWN,
  VIDEO,
  AUDIO,
};

/*!
 * \brief What an init segment says about its one track.
 *
 * `codec` uses Kodi's codec names ("h264", "av1", "vp9", "aac", "eac3", "opus"), empty when the codec
 * isn't one of those. `extraData` is what Kodi's decoder for that codec takes: the MP4 decoder
 * configuration record (avcC, av1C), AAC's AudioSpecificConfig, or WebM's CodecPrivate (OpusHead).
 */
struct TrackInfo
{
  TrackType type = TrackType::UNKNOWN;
  uint32_t trackId = 0;
  /*! Ticks per second of the sample times. */
  uint32_t timescale = 0;
  std::string codec;
  std::vector<uint8_t> extraData;
  uint32_t width = 0;
  uint32_t height = 0;
  uint32_t channels = 0;
  uint32_t sampleRate = 0;
  uint32_t bitsPerSample = 0;
  /*! A sample's duration when its fragment or block doesn't give one, in ticks; 0 when unknown. */
  uint32_t defaultSampleDuration = 0;
  /*! MP4 only: trex's default sample size and flags. */
  uint32_t defaultSampleSize = 0;
  uint32_t defaultSampleFlags = 0;
};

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

} // namespace sabr::media
