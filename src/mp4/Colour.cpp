/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "Colour.h"

namespace sabr::mp4
{

namespace
{

constexpr double CHROMATICITY_UNIT = 0.00002;
constexpr double LUMINANCE_UNIT = 0.0001;
constexpr uint8_t FULL_RANGE_FLAG = 0x80;

// mdcv lists the primaries green, blue, red; media::MasteringDisplay keeps red, green, blue.
constexpr int MDCV_TO_RGB[3] = {1, 2, 0};

void ReadNclx(const Box& colr, media::Colour& colour)
{
  ByteReader reader(colr.data, colr.size);
  if (reader.U32() != FourCC("nclx"))
    return;
  const uint16_t primaries = reader.U16();
  const uint16_t transfer = reader.U16();
  const uint16_t matrix = reader.U16();
  const uint8_t flags = reader.U8();
  if (reader.Failed())
    return;
  colour.primaries = primaries;
  colour.transfer = transfer;
  colour.matrix = matrix;
  colour.range = flags & FULL_RANGE_FLAG ? media::ColourRange::FULL : media::ColourRange::LIMITED;
}

void ReadMdcv(const Box& mdcv, media::Colour& colour)
{
  ByteReader reader(mdcv.data, mdcv.size);
  media::MasteringDisplay display;
  for (int primary : MDCV_TO_RGB)
  {
    display.primaries[primary][0] = reader.U16() * CHROMATICITY_UNIT;
    display.primaries[primary][1] = reader.U16() * CHROMATICITY_UNIT;
  }
  display.whitePoint[0] = reader.U16() * CHROMATICITY_UNIT;
  display.whitePoint[1] = reader.U16() * CHROMATICITY_UNIT;
  display.luminanceMax = reader.U32() * LUMINANCE_UNIT;
  display.luminanceMin = reader.U32() * LUMINANCE_UNIT;
  if (reader.Failed())
    return;
  colour.masteringDisplay = display;
  colour.hasMasteringDisplay = true;
}

void ReadClli(const Box& clli, media::Colour& colour)
{
  ByteReader reader(clli.data, clli.size);
  const uint16_t maxContentLight = reader.U16();
  const uint16_t maxFrameAverageLight = reader.U16();
  if (reader.Failed())
    return;
  colour.maxContentLight = maxContentLight;
  colour.maxFrameAverageLight = maxFrameAverageLight;
  colour.hasContentLight = true;
}

} // namespace

void ReadColour(const Box& children, media::Colour& colour)
{
  Box box;
  if (FindChild(children, FourCC("colr"), box))
    ReadNclx(box, colour);
  if (FindChild(children, FourCC("mdcv"), box))
    ReadMdcv(box, colour);
  if (FindChild(children, FourCC("clli"), box))
    ReadClli(box, colour);
}

} // namespace sabr::mp4
