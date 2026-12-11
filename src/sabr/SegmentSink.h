/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include "Messages.h"

#include <cstdint>
#include <vector>

namespace sabr
{

/*! \brief Which stream a segment belongs to. Formats change within a stream (quality, audio track). */
enum class SegmentKind
{
  AUDIO,
  VIDEO,
};

/*! \brief Receives the whole segments a Session assembles from a reply's MEDIA parts. */
class SegmentSink
{
public:
  virtual ~SegmentSink() = default;

  /*! \brief A format's init segment, delivered once per format. */
  virtual void OnInitSegment(SegmentKind kind,
                             const FormatId& format,
                             const std::vector<uint8_t>& data) = 0;

  /*! \brief A media segment not delivered before, in the order the server sent it. */
  virtual void OnMediaSegment(SegmentKind kind,
                              const FormatId& format,
                              const MediaHeader& header,
                              const std::vector<uint8_t>& data) = 0;

  /*!
   * \brief A media segment still arriving, that OnMediaSegment() will give whole: `dataSoFar` is all of
   *        it that has arrived, so its first frames can be played before the rest arrives.
   */
  virtual void OnMediaProgress(SegmentKind /*kind*/,
                               const FormatId& /*format*/,
                               const MediaHeader& /*header*/,
                               const std::vector<uint8_t>& /*dataSoFar*/)
  {
  }
};

} // namespace sabr
