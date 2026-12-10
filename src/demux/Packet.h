/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include <cstdint>
#include <vector>

namespace sabr::demux
{

/*! \brief The streams the add-on offers Kodi; the values are Kodi's stream ids. */
enum StreamId : int
{
  STREAM_VIDEO = 1,
  STREAM_AUDIO = 2,
};

/*! \brief One sample ready for Kodi: times in microseconds, Kodi's DVD_TIME_BASE. */
struct Packet
{
  StreamId stream = STREAM_VIDEO;
  int64_t dtsUs = 0;
  int64_t ptsUs = 0;
  int64_t durationUs = 0;
  bool keyframe = false;
  /*! Which of the stream's init segments the packet follows; it changes when the format does. */
  uint32_t generation = 0;
  std::vector<uint8_t> data;
};

} // namespace sabr::demux
