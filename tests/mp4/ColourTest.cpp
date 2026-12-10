/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "Mp4Builder.h"
#include "mp4/Colour.h"

#include <gtest/gtest.h>

using namespace sabr;
using namespace mp4test;

namespace
{

// The colour boxes of YouTube's HDR AV1 (itag 694), byte for byte.
const Bytes COLR = MakeBox("colr", {'n', 'c', 'l', 'x', 0x00, 0x09, 0x00, 0x10, 0x00, 0x09, 0x00});
const Bytes MDCV =
    MakeBox("mdcv", {0x2f, 0xda, 0x89, 0x4e, 0x1a, 0xf4, 0x0a, 0x28, 0x84, 0x6c, 0x3e, 0xe4,
                     0x3d, 0x13, 0x40, 0x42, 0x00, 0x98, 0x96, 0x80, 0x00, 0x00, 0x00, 0x01});
const Bytes CLLI = MakeBox("clli", {0x04, 0x4c, 0x00, 0xb4});

media::Colour Read(const Bytes& children)
{
  mp4::Box box;
  box.data = children.data();
  box.size = children.size();
  media::Colour colour;
  mp4::ReadColour(box, colour);
  return colour;
}

} // namespace

TEST(Mp4Colour, ReadsNclx)
{
  const media::Colour colour = Read(COLR);
  EXPECT_EQ(colour.primaries, 9u);
  EXPECT_EQ(colour.transfer, 16u);
  EXPECT_EQ(colour.matrix, 9u);
  EXPECT_EQ(colour.range, media::ColourRange::LIMITED);
  EXPECT_FALSE(colour.hasMasteringDisplay);
  EXPECT_FALSE(colour.hasContentLight);
}

TEST(Mp4Colour, ReadsFullRange)
{
  const Bytes colr = MakeBox("colr", {'n', 'c', 'l', 'x', 0, 1, 0, 1, 0, 1, 0x80});
  EXPECT_EQ(Read(colr).range, media::ColourRange::FULL);
}

TEST(Mp4Colour, ReadsTheMasteringDisplayInRgbOrder)
{
  const media::Colour colour = Read(Cat({COLR, MDCV}));
  ASSERT_TRUE(colour.hasMasteringDisplay);
  const media::MasteringDisplay& display = colour.masteringDisplay;
  EXPECT_NEAR(display.primaries[0][0], 0.678, 1e-9); // red
  EXPECT_NEAR(display.primaries[0][1], 0.322, 1e-9);
  EXPECT_NEAR(display.primaries[1][0], 0.245, 1e-9); // green
  EXPECT_NEAR(display.primaries[1][1], 0.703, 1e-9);
  EXPECT_NEAR(display.primaries[2][0], 0.138, 1e-9); // blue
  EXPECT_NEAR(display.primaries[2][1], 0.052, 1e-9);
  EXPECT_NEAR(display.whitePoint[0], 0.3127, 1e-9);
  EXPECT_NEAR(display.whitePoint[1], 0.329, 1e-9);
  EXPECT_NEAR(display.luminanceMax, 1000, 1e-9);
  EXPECT_NEAR(display.luminanceMin, 0.0001, 1e-12);
}

TEST(Mp4Colour, ReadsContentLightLevels)
{
  const media::Colour colour = Read(Cat({COLR, MDCV, CLLI}));
  ASSERT_TRUE(colour.hasContentLight);
  EXPECT_EQ(colour.maxContentLight, 1100u);
  EXPECT_EQ(colour.maxFrameAverageLight, 180u);
}

TEST(Mp4Colour, IgnoresQuickTimeNclc)
{
  const Bytes colr = MakeBox("colr", {'n', 'c', 'l', 'c', 0, 9, 0, 16, 0, 9});
  EXPECT_EQ(Read(colr).transfer, 2u);
}

TEST(Mp4Colour, IgnoresTruncatedBoxes)
{
  const media::Colour colour = Read(Cat({MakeBox("mdcv", {0x2f, 0xda}), MakeBox("clli", {0x04})}));
  EXPECT_FALSE(colour.hasMasteringDisplay);
  EXPECT_FALSE(colour.hasContentLight);
}
