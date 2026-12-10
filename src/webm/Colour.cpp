/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "Colour.h"

#include "Ids.h"

namespace sabr::webm
{

namespace
{

// Range values
constexpr uint64_t RANGE_BROADCAST = 1;
constexpr uint64_t RANGE_FULL = 2;

uint32_t ChildCode(const Element& parent, uint32_t id, uint32_t fallback)
{
  Element child;
  return FindChild(parent, id, child) ? static_cast<uint32_t>(ReadUnsigned(child)) : fallback;
}

double ChildFloat(const Element& parent, uint32_t id)
{
  Element child;
  return FindChild(parent, id, child) ? ReadFloat(child) : 0;
}

media::ColourRange RangeOf(const Element& colour)
{
  switch (ChildCode(colour, ID_RANGE, 0))
  {
    case RANGE_BROADCAST:
      return media::ColourRange::LIMITED;
    case RANGE_FULL:
      return media::ColourRange::FULL;
    default:
      return media::ColourRange::UNKNOWN;
  }
}

void ReadContentLight(const Element& colour, media::Colour& out)
{
  Element maxCll, maxFall;
  out.hasContentLight =
      FindChild(colour, ID_MAX_CLL, maxCll) && FindChild(colour, ID_MAX_FALL, maxFall);
  if (!out.hasContentLight)
    return;
  out.maxContentLight = static_cast<uint32_t>(ReadUnsigned(maxCll));
  out.maxFrameAverageLight = static_cast<uint32_t>(ReadUnsigned(maxFall));
}

void ReadMasteringDisplay(const Element& colour, media::Colour& out)
{
  Element metadata;
  out.hasMasteringDisplay = FindChild(colour, ID_MASTERING_METADATA, metadata);
  if (!out.hasMasteringDisplay)
    return;
  media::MasteringDisplay& display = out.masteringDisplay;
  display.primaries[0][0] = ChildFloat(metadata, ID_PRIMARY_R_CHROMATICITY_X);
  display.primaries[0][1] = ChildFloat(metadata, ID_PRIMARY_R_CHROMATICITY_Y);
  display.primaries[1][0] = ChildFloat(metadata, ID_PRIMARY_G_CHROMATICITY_X);
  display.primaries[1][1] = ChildFloat(metadata, ID_PRIMARY_G_CHROMATICITY_Y);
  display.primaries[2][0] = ChildFloat(metadata, ID_PRIMARY_B_CHROMATICITY_X);
  display.primaries[2][1] = ChildFloat(metadata, ID_PRIMARY_B_CHROMATICITY_Y);
  display.whitePoint[0] = ChildFloat(metadata, ID_WHITE_POINT_CHROMATICITY_X);
  display.whitePoint[1] = ChildFloat(metadata, ID_WHITE_POINT_CHROMATICITY_Y);
  display.luminanceMax = ChildFloat(metadata, ID_LUMINANCE_MAX);
  display.luminanceMin = ChildFloat(metadata, ID_LUMINANCE_MIN);
}

} // namespace

void ReadColour(const Element& video, media::Colour& colour)
{
  Element element;
  if (!FindChild(video, ID_COLOUR, element))
    return;
  colour.matrix = ChildCode(element, ID_MATRIX_COEFFICIENTS, colour.matrix);
  colour.primaries = ChildCode(element, ID_PRIMARIES, colour.primaries);
  colour.transfer = ChildCode(element, ID_TRANSFER_CHARACTERISTICS, colour.transfer);
  colour.range = RangeOf(element);
  ReadContentLight(element, colour);
  ReadMasteringDisplay(element, colour);
}

} // namespace sabr::webm
