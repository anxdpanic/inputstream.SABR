/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include <cstdint>

namespace sabr::webm
{

/*! \brief The Matroska/WebM element ids the add-on reads, as the specification writes them. */
enum ElementId : uint32_t
{
  ID_EBML = 0x1A45DFA3,
  ID_SEGMENT = 0x18538067,
  ID_INFO = 0x1549A966,
  ID_TIMECODE_SCALE = 0x2AD7B1,
  ID_TRACKS = 0x1654AE6B,
  ID_TRACK_ENTRY = 0xAE,
  ID_TRACK_NUMBER = 0xD7,
  ID_TRACK_TYPE = 0x83,
  ID_CODEC_ID = 0x86,
  ID_CODEC_PRIVATE = 0x63A2,
  ID_DEFAULT_DURATION = 0x23E383,
  ID_VIDEO = 0xE0,
  ID_PIXEL_WIDTH = 0xB0,
  ID_PIXEL_HEIGHT = 0xBA,
  ID_AUDIO = 0xE1,
  ID_SAMPLING_FREQUENCY = 0xB5,
  ID_CHANNELS = 0x9F,
  ID_BIT_DEPTH = 0x6264,
  ID_CLUSTER = 0x1F43B675,
  ID_TIMECODE = 0xE7,
  ID_SIMPLE_BLOCK = 0xA3,
  ID_BLOCK_GROUP = 0xA0,
  ID_BLOCK = 0xA1,
  ID_BLOCK_DURATION = 0x9B,
  ID_REFERENCE_BLOCK = 0xFB,
};

/*! \brief TrackType values. */
enum MatroskaTrackType : uint64_t
{
  TRACK_TYPE_VIDEO = 1,
  TRACK_TYPE_AUDIO = 2,
};

} // namespace sabr::webm
