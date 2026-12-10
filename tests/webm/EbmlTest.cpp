/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "webm/Ebml.h"
#include "webm/WebmBuilder.h"

#include <gtest/gtest.h>

using namespace sabr::webm;
using namespace webmtest;

TEST(WebmVint, ReadsEachLength)
{
  uint64_t value;
  const Bytes one{0x81};
  EXPECT_EQ(ReadVint(one.data(), one.size(), false, value), 1u);
  EXPECT_EQ(value, 1u);
  const Bytes two{0x40, 0x02};
  EXPECT_EQ(ReadVint(two.data(), two.size(), false, value), 2u);
  EXPECT_EQ(value, 2u);
  const Bytes eight{0x01, 0, 0, 0, 0, 0, 0x01, 0x00};
  EXPECT_EQ(ReadVint(eight.data(), eight.size(), false, value), 8u);
  EXPECT_EQ(value, 256u);
}

TEST(WebmVint, KeepsTheMarkerForIds)
{
  uint64_t value;
  const Bytes id{0x1A, 0x45, 0xDF, 0xA3};
  EXPECT_EQ(ReadVint(id.data(), id.size(), true, value), 4u);
  EXPECT_EQ(value, 0x1A45DFA3u);
}

TEST(WebmVint, RejectsZeroAndTruncatedVints)
{
  uint64_t value;
  const Bytes zero{0x00, 0x01};
  EXPECT_EQ(ReadVint(zero.data(), zero.size(), false, value), 0u);
  const Bytes truncated{0x40};
  EXPECT_EQ(ReadVint(truncated.data(), truncated.size(), false, value), 0u);
  EXPECT_EQ(ReadVint(nullptr, 0, false, value), 0u);
}

TEST(WebmElements, WalksSiblings)
{
  const Bytes data = Cat({MakeUnsigned(0xD7, 1), MakeString(0x86, "V_VP9")});
  ElementReader reader(data.data(), data.size());
  Element element;
  ASSERT_TRUE(reader.Next(element));
  EXPECT_EQ(element.id, 0xD7u);
  EXPECT_EQ(ReadUnsigned(element), 1u);
  ASSERT_TRUE(reader.Next(element));
  EXPECT_EQ(element.id, 0x86u);
  EXPECT_EQ(ReadString(element), "V_VP9");
  EXPECT_FALSE(element.truncated);
  EXPECT_FALSE(reader.Next(element));
  EXPECT_FALSE(reader.Failed());
}

TEST(WebmElements, ClampsAnElementLongerThanTheBuffer)
{
  // As SABR sends an init segment: the Segment claims the whole file's size.
  const Bytes data = MakeElementClaiming(0x18538067, 971124629, MakeUnsigned(0x2AD7B1, 1000000));
  Element segment, scale;
  ASSERT_TRUE(FindElement(data.data(), data.size(), 0x18538067, segment));
  EXPECT_TRUE(segment.truncated);
  ASSERT_TRUE(FindChild(segment, 0x2AD7B1, scale));
  EXPECT_EQ(ReadUnsigned(scale), 1000000u);
}

TEST(WebmElements, TreatsAnUnknownSizeAsRunningToTheEnd)
{
  const Bytes data = Cat(
      {Id(0x1F43B675), {0x01, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF}, MakeUnsigned(0xE7, 42)});
  Element cluster, timecode;
  ASSERT_TRUE(FindElement(data.data(), data.size(), 0x1F43B675, cluster));
  EXPECT_TRUE(cluster.truncated);
  ASSERT_TRUE(FindChild(cluster, 0xE7, timecode));
  EXPECT_EQ(ReadUnsigned(timecode), 42u);
}

TEST(WebmElements, FailsOnAMalformedHeader)
{
  const Bytes data{0x00, 0x81, 0x00};
  ElementReader reader(data.data(), data.size());
  Element element;
  EXPECT_FALSE(reader.Next(element));
  EXPECT_TRUE(reader.Failed());
}

TEST(WebmValues, ReadsFloats)
{
  const Bytes narrow = MakeFloat(0xB5, 48000.0f);
  Element element;
  ASSERT_TRUE(FindElement(narrow.data(), narrow.size(), 0xB5, element));
  EXPECT_DOUBLE_EQ(ReadFloat(element), 48000.0);
  const Bytes wide = MakeElement(0x4489, {0x40, 0x45, 0, 0, 0, 0, 0, 0});
  ASSERT_TRUE(FindElement(wide.data(), wide.size(), 0x4489, element));
  EXPECT_DOUBLE_EQ(ReadFloat(element), 42.0);
}

TEST(WebmValues, ReadsPaddedStringsAndBinary)
{
  const Bytes data = MakeElement(0x86, {'A', '_', 'O', 'P', 'U', 'S', 0, 0});
  Element element;
  ASSERT_TRUE(FindElement(data.data(), data.size(), 0x86, element));
  EXPECT_EQ(ReadString(element), "A_OPUS");
  EXPECT_EQ(ReadBinary(element).size(), 8u);
}

TEST(WebmValues, ReadsEmptyUnsignedAsZero)
{
  const Bytes data = MakeElement(0x83, {});
  Element element;
  ASSERT_TRUE(FindElement(data.data(), data.size(), 0x83, element));
  EXPECT_EQ(ReadUnsigned(element), 0u);
}
