/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "Mp4Builder.h"
#include "mp4/Boxes.h"

#include <gtest/gtest.h>

using namespace sabr::mp4;
using namespace mp4test;

TEST(Mp4ByteReader, ReadsBigEndianNumbers)
{
  const Bytes data = Cat({{0x01}, U16(0x0203), {0x04, 0x05, 0x06}, U32(0x0708090A), U64(42)});
  ByteReader reader(data.data(), data.size());
  EXPECT_EQ(reader.U8(), 0x01);
  EXPECT_EQ(reader.U16(), 0x0203);
  EXPECT_EQ(reader.U24(), 0x040506u);
  EXPECT_EQ(reader.U32(), 0x0708090Au);
  EXPECT_EQ(reader.U64(), 42u);
  EXPECT_FALSE(reader.Failed());
  EXPECT_EQ(reader.Remaining(), 0u);
}

TEST(Mp4ByteReader, FailsPastTheEnd)
{
  const Bytes data{1, 2};
  ByteReader reader(data.data(), data.size());
  EXPECT_EQ(reader.U32(), 0u);
  EXPECT_TRUE(reader.Failed());
  EXPECT_EQ(reader.U8(), 0u);
}

TEST(Mp4BoxReader, WalksSiblingBoxes)
{
  const Bytes data = Cat({MakeBox("ftyp", {1, 2}), MakeBox("moov", {3})});
  BoxReader reader(data.data(), data.size());
  Box box;
  ASSERT_TRUE(reader.Next(box));
  EXPECT_EQ(box.type, FourCC("ftyp"));
  EXPECT_EQ(box.size, 2u);
  EXPECT_EQ(box.start, data.data());
  ASSERT_TRUE(reader.Next(box));
  EXPECT_EQ(box.type, FourCC("moov"));
  EXPECT_EQ(box.data[0], 3);
  EXPECT_FALSE(reader.Next(box));
  EXPECT_FALSE(reader.Failed());
}

TEST(Mp4BoxReader, ReadsLargeSize)
{
  const Bytes data = Cat({U32(1), {'m', 'd', 'a', 't'}, U64(16 + 3), {7, 8, 9}});
  BoxReader reader(data.data(), data.size());
  Box box;
  ASSERT_TRUE(reader.Next(box));
  EXPECT_EQ(box.type, FourCC("mdat"));
  EXPECT_EQ(box.size, 3u);
  EXPECT_EQ(box.data[0], 7);
}

TEST(Mp4BoxReader, ReadsBoxRunningToTheEnd)
{
  const Bytes data = Cat({U32(0), {'m', 'd', 'a', 't'}, {1, 2, 3, 4}});
  BoxReader reader(data.data(), data.size());
  Box box;
  ASSERT_TRUE(reader.Next(box));
  EXPECT_EQ(box.size, 4u);
}

TEST(Mp4BoxReader, FailsOnBoxPastTheEnd)
{
  const Bytes data = Cat({U32(100), {'m', 'o', 'o', 'v'}, {1}});
  BoxReader reader(data.data(), data.size());
  Box box;
  EXPECT_FALSE(reader.Next(box));
  EXPECT_TRUE(reader.Failed());
}

TEST(Mp4BoxReader, FailsOnSizeSmallerThanItsHeader)
{
  const Bytes data = Cat({U32(4), {'m', 'o', 'o', 'v'}});
  BoxReader reader(data.data(), data.size());
  Box box;
  EXPECT_FALSE(reader.Next(box));
  EXPECT_TRUE(reader.Failed());
}

TEST(Mp4FindBox, FindsChildren)
{
  const Bytes data =
      MakeBox("moov", Cat({MakeBox("mvhd", {}), MakeBox("trak", MakeBox("tkhd", {5}))}));
  Box moov, trak, tkhd;
  ASSERT_TRUE(FindBox(data.data(), data.size(), FourCC("moov"), moov));
  ASSERT_TRUE(FindChild(moov, FourCC("trak"), trak));
  ASSERT_TRUE(FindChild(trak, FourCC("tkhd"), tkhd));
  EXPECT_EQ(tkhd.data[0], 5);
  EXPECT_FALSE(FindChild(moov, FourCC("mvex"), tkhd));
}
