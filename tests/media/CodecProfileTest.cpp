/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "media/CodecProfile.h"

#include <gtest/gtest.h>

using namespace sabr::media;
using Bytes = std::vector<uint8_t>;

TEST(CodecProfile, ReadsH264ProfileIdc)
{
  // YouTube's itag 299 avcC: High profile.
  EXPECT_EQ(H264Profile({0x01, 0x64, 0x00, 0x2a, 0xff}), 100);
  EXPECT_EQ(H264Profile({0x01}), -1);
}

TEST(CodecProfile, ReadsAv1SeqProfile)
{
  // YouTube's itag 694 av1C: Main, 10-bit.
  EXPECT_EQ(Av1Profile({0x81, 0x00, 0x4c, 0x00}), 0);
  EXPECT_EQ(Av1Profile({0x81, 0x20 | 0x08}), 1);
  EXPECT_EQ(Av1Profile({0x81}), -1);
}

TEST(CodecProfile, ReadsTheVp9ProfileFeature)
{
  // YouTube's itag 330 CodecPrivate: profile 2, level 11, 10-bit, 4:2:0.
  EXPECT_EQ(Vp9Profile({0x01, 0x01, 0x02, 0x02, 0x01, 0x0b, 0x03, 0x01, 0x0a, 0x04, 0x01, 0x00}),
            2);
  EXPECT_EQ(Vp9Profile({0x02, 0x01, 0x0b, 0x01, 0x01, 0x00}), 0);
}

TEST(CodecProfile, HasNoVp9ProfileWithoutTheFeature)
{
  EXPECT_EQ(Vp9Profile({}), -1);
  EXPECT_EQ(Vp9Profile({0x02, 0x01, 0x0b}), -1);
  EXPECT_EQ(Vp9Profile({0x01, 0x05, 0x02}), -1);
}
