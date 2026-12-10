/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "webm/Colour.h"
#include "webm/WebmBuilder.h"

#include <gtest/gtest.h>

using namespace sabr;
using namespace webmtest;

namespace
{

/*! A Video element as YouTube's HDR VP9 (itag 330) carries it. */
Bytes HdrVideo()
{
  const Bytes mastering = MakeElement(
      0x55D0, Cat({MakeFloat(0x55D1, 0.678f), MakeFloat(0x55D2, 0.322f), MakeFloat(0x55D3, 0.245f),
                   MakeFloat(0x55D4, 0.703f), MakeFloat(0x55D5, 0.138f), MakeFloat(0x55D6, 0.052f),
                   MakeFloat(0x55D7, 0.3127f), MakeFloat(0x55D8, 0.329f),
                   MakeFloat(0x55D9, 1000.0f), MakeFloat(0x55DA, 0.0001f)}));
  const Bytes colour =
      MakeElement(0x55B0, Cat({MakeUnsigned(0x55B1, 9), MakeUnsigned(0x55B9, 1),
                               MakeUnsigned(0x55BA, 16), MakeUnsigned(0x55BB, 9),
                               MakeUnsigned(0x55BC, 1100), MakeUnsigned(0x55BD, 180), mastering}));
  return MakeElement(0xE0, Cat({MakeUnsigned(0xB0, 256), MakeUnsigned(0xBA, 144), colour}));
}

media::Colour Read(const Bytes& video)
{
  webm::Element element;
  EXPECT_TRUE(webm::FindElement(video.data(), video.size(), 0xE0, element));
  media::Colour colour;
  webm::ReadColour(element, colour);
  return colour;
}

} // namespace

TEST(WebmColour, ReadsAnHdrDescription)
{
  const media::Colour colour = Read(HdrVideo());
  EXPECT_EQ(colour.matrix, 9u);
  EXPECT_EQ(colour.primaries, 9u);
  EXPECT_EQ(colour.transfer, 16u);
  EXPECT_EQ(colour.range, media::ColourRange::LIMITED);
  ASSERT_TRUE(colour.hasContentLight);
  EXPECT_EQ(colour.maxContentLight, 1100u);
  EXPECT_EQ(colour.maxFrameAverageLight, 180u);
  ASSERT_TRUE(colour.hasMasteringDisplay);
  const media::MasteringDisplay& display = colour.masteringDisplay;
  EXPECT_NEAR(display.primaries[0][0], 0.678, 1e-6);
  EXPECT_NEAR(display.primaries[1][1], 0.703, 1e-6);
  EXPECT_NEAR(display.primaries[2][1], 0.052, 1e-6);
  EXPECT_NEAR(display.whitePoint[0], 0.3127, 1e-6);
  EXPECT_NEAR(display.luminanceMax, 1000, 1e-3);
  EXPECT_NEAR(display.luminanceMin, 0.0001, 1e-9);
}

TEST(WebmColour, ReadsAnSdrDescription)
{
  // As YouTube's SDR VP9 (itag 303) carries it: BT.709 throughout, no HDR metadata.
  const Bytes colour = MakeElement(0x55B0, Cat({MakeUnsigned(0x55B1, 1), MakeUnsigned(0x55B9, 1),
                                                MakeUnsigned(0x55BA, 1), MakeUnsigned(0x55BB, 1)}));
  const media::Colour read = Read(MakeElement(0xE0, colour));
  EXPECT_EQ(read.matrix, 1u);
  EXPECT_EQ(read.transfer, 1u);
  EXPECT_FALSE(read.hasContentLight);
  EXPECT_FALSE(read.hasMasteringDisplay);
}

TEST(WebmColour, LeavesTheDefaultsWithoutAColourElement)
{
  const media::Colour colour = Read(MakeElement(0xE0, MakeUnsigned(0xB0, 1920)));
  EXPECT_EQ(colour.matrix, 2u);
  EXPECT_EQ(colour.primaries, 2u);
  EXPECT_EQ(colour.transfer, 2u);
  EXPECT_EQ(colour.range, media::ColourRange::UNKNOWN);
}

TEST(WebmColour, ReadsFullRange)
{
  const Bytes colour = MakeElement(0x55B0, MakeUnsigned(0x55B9, 2));
  EXPECT_EQ(Read(MakeElement(0xE0, colour)).range, media::ColourRange::FULL);
}
