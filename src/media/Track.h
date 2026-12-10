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

/*! \brief Whether video samples use the full range of values or the limited (broadcast) range. */
enum class ColourRange
{
  UNKNOWN,
  LIMITED,
  FULL,
};

/*!
 * \brief The display a video was mastered on (SMPTE ST 2086), in CIE 1931 xy and candelas per square
 *        metre.
 */
struct MasteringDisplay
{
  /*! x and y of the red, green and blue primaries, in that order. */
  double primaries[3][2] = {};
  double whitePoint[2] = {};
  double luminanceMax = 0;
  double luminanceMin = 0;
};

/*!
 * \brief How a video's sample values map to colours, which is what HDR playback needs.
 *
 * `matrix`, `primaries` and `transfer` are the ISO/IEC 23001-8 code points both WebM and MP4 store
 * (9, 9 and 16 for BT.2020 with PQ; 2 means unspecified), which are also the numbers Kodi's colour
 * enums use.
 */
struct Colour
{
  uint32_t matrix = 2;
  uint32_t primaries = 2;
  uint32_t transfer = 2;
  ColourRange range = ColourRange::UNKNOWN;
  bool hasMasteringDisplay = false;
  MasteringDisplay masteringDisplay;
  /*! Content light levels (CTA-861.3): brightest pixel and brightest frame average, cd/m². */
  bool hasContentLight = false;
  uint32_t maxContentLight = 0;
  uint32_t maxFrameAverageLight = 0;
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
  /*!
   * The codec's own profile number, -1 when unknown: H.264's profile_idc (100 for High), VP9's profile
   * (2 for 10-bit 4:2:0) or AV1's seq_profile (0 for Main).
   */
  int profile = -1;
  std::vector<uint8_t> extraData;
  uint32_t width = 0;
  uint32_t height = 0;
  /*! Video only: the colour description, when the container gives one. */
  Colour colour;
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
