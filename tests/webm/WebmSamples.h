/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include "WebmBuilder.h"

/*!
 * \file
 * \brief Whole WebM init and media segments for tests above the WebM parser: one Opus track, and
 *        clusters of equally spaced one-byte keyframes.
 */

namespace webmtest
{

/*! An Opus init segment with millisecond ticks, as SABR sends one. */
inline Bytes OpusInitSegment()
{
  const Bytes entry =
      Cat({MakeUnsigned(0xD7, 1), MakeUnsigned(0x83, 2), MakeString(0x86, "A_OPUS"),
           MakeElement(0x63A2, {'O', 'p', 'u', 's', 'H', 'e', 'a', 'd'}),
           MakeElement(0xE1, Cat({MakeFloat(0xB5, 48000.0f), MakeUnsigned(0x9F, 2)}))});
  const Bytes body = Cat({MakeElement(0x1549A966, MakeUnsigned(0x2AD7B1, 1000000)),
                          MakeElement(0x1654AE6B, MakeElement(0xAE, entry))});
  return Cat({MakeElement(0x1A45DFA3, MakeString(0x4282, "webm")),
              MakeElementClaiming(0x18538067, 1000000, body)});
}

/*! A cluster at `timecode` ms of `count` keyframes `step` ms apart; frame i's byte is firstByte + i. */
inline Bytes ClusterOf(uint64_t timecode, int count, int step, uint8_t firstByte)
{
  Bytes blocks;
  for (int i = 0; i < count; ++i)
  {
    const int16_t time = static_cast<int16_t>(i * step);
    blocks = Cat({blocks, MakeElement(0xA3, {0x81, static_cast<uint8_t>(time >> 8),
                                             static_cast<uint8_t>(time), 0x80,
                                             static_cast<uint8_t>(firstByte + i)})});
  }
  return MakeElement(0x1F43B675, Cat({MakeUnsigned(0xE7, timecode), blocks}));
}

} // namespace webmtest
