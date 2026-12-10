/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include "Mp4Builder.h"

/*!
 * \file
 * \brief Whole init and media segments for tests above the MP4 parser: one track, E-AC-3 audio or
 *        H.264 video, and media segments of equal-length samples.
 */

namespace mp4test
{

/*! An init segment for one track; the handler is "soun" or "vide". */
inline Bytes InitSegmentFor(const std::string& handler, uint32_t timescale)
{
  const Bytes entry =
      handler == "soun"
          ? MakeBox("ec-3", Cat({Zeros(16), U16(2), U16(16), Zeros(4), U32(48000u << 16)}))
          : MakeBox("avc1",
                    Cat({Zeros(24), U16(1280), U16(720), Zeros(50), MakeBox("avcC", {1, 2, 3})}));
  const Bytes stsd = MakeFullBox("stsd", 0, 0, Cat({U32(1), entry}));
  const Bytes mdia = MakeBox(
      "mdia",
      Cat({MakeFullBox("mdhd", 0, 0, Cat({U32(0), U32(0), U32(timescale), U32(0), Zeros(4)})),
           MakeFullBox("hdlr", 0, 0,
                       Cat({U32(0), Bytes(handler.begin(), handler.end()), Zeros(13)})),
           MakeBox("minf", MakeBox("stbl", stsd))}));
  const Bytes trak = MakeBox(
      "trak", Cat({MakeFullBox("tkhd", 0, 7, Cat({U32(0), U32(0), U32(1), Zeros(68)})), mdia}));
  return MakeBox("moov", trak);
}

/*!
 * A media segment of `count` samples of `duration` ticks each, starting at `decodeTime`; sample i's
 * single byte is `firstByte + i`, and only the first sample is a sync sample.
 */
inline Bytes MediaSegmentFor(uint64_t decodeTime,
                             uint32_t duration,
                             uint32_t count,
                             uint8_t firstByte)
{
  constexpr uint32_t DEFAULT_BASE_IS_MOOF = 0x020000;
  constexpr uint32_t DEFAULTS = 0x08 | 0x10 | 0x20;
  const Bytes tfhd = MakeFullBox("tfhd", 0, DEFAULTS | DEFAULT_BASE_IS_MOOF,
                                 Cat({U32(1), U32(duration), U32(1), U32(0x00010000)}));
  const Bytes tfdt = MakeFullBox("tfdt", 1, 0, U64(decodeTime));
  auto moofWith = [&](uint32_t dataOffset)
  {
    const Bytes trun =
        MakeFullBox("trun", 0, 0x000001 | 0x000004, Cat({U32(count), U32(dataOffset), U32(0)}));
    return MakeBox("moof", MakeBox("traf", Cat({tfhd, tfdt, trun})));
  };
  Bytes payload(count);
  for (uint32_t i = 0; i < count; ++i)
    payload[i] = static_cast<uint8_t>(firstByte + i);
  const Bytes moof = moofWith(static_cast<uint32_t>(moofWith(0).size() + 8));
  return Cat({moof, MakeBox("mdat", payload)});
}

} // namespace mp4test
