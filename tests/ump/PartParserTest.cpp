/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "ump/PartParser.h"

#include <gtest/gtest.h>

using namespace sabr::ump;
using Bytes = std::vector<uint8_t>;

namespace
{
void Feed(PartParser& parser, const Bytes& bytes)
{
  parser.Feed(bytes.data(), bytes.size());
}
} // namespace

TEST(UmpVarint, DecodesOneByte)
{
  const Bytes bytes{0x7F};
  EXPECT_EQ(VarintLength(bytes[0]), 1u);
  EXPECT_EQ(DecodeVarint(bytes.data()), 127u);
}

TEST(UmpVarint, DecodesTwoBytes)
{
  const Bytes bytes{0x80 | 0x05, 0x02};
  EXPECT_EQ(VarintLength(bytes[0]), 2u);
  EXPECT_EQ(DecodeVarint(bytes.data()), 5u + 64 * 2);
}

TEST(UmpVarint, DecodesThreeBytes)
{
  const Bytes bytes{0xC0 | 0x03, 0x10, 0x01};
  EXPECT_EQ(VarintLength(bytes[0]), 3u);
  EXPECT_EQ(DecodeVarint(bytes.data()), 3u + 32 * (0x10 + 256 * 0x01));
}

TEST(UmpVarint, DecodesFourBytes)
{
  const Bytes bytes{0xE0 | 0x0F, 0x01, 0x02, 0x03};
  EXPECT_EQ(VarintLength(bytes[0]), 4u);
  EXPECT_EQ(DecodeVarint(bytes.data()), 15u + 16 * 0x030201);
}

TEST(UmpVarint, DecodesFiveBytes)
{
  const Bytes bytes{0xF0, 0x78, 0x56, 0x34, 0x12};
  EXPECT_EQ(VarintLength(bytes[0]), 5u);
  EXPECT_EQ(DecodeVarint(bytes.data()), 0x12345678u);
}

TEST(UmpPartParser, ReadsOnePart)
{
  PartParser parser;
  Feed(parser, {20, 3, 'a', 'b', 'c'});
  Part part;
  ASSERT_TRUE(parser.Next(part));
  EXPECT_EQ(part.type, 20u);
  EXPECT_EQ(part.payload, (Bytes{'a', 'b', 'c'}));
  EXPECT_FALSE(parser.Next(part));
  EXPECT_EQ(parser.Pending(), 0u);
}

TEST(UmpPartParser, ReadsEmptyPayload)
{
  PartParser parser;
  Feed(parser, {22, 0});
  Part part;
  ASSERT_TRUE(parser.Next(part));
  EXPECT_EQ(part.type, 22u);
  EXPECT_TRUE(part.payload.empty());
}

TEST(UmpPartParser, ReadsSeveralParts)
{
  PartParser parser;
  Feed(parser, {20, 1, 'x', 21, 2, 'y', 'z', 22, 1, 'w'});
  Part part;
  ASSERT_TRUE(parser.Next(part));
  EXPECT_EQ(part.type, 20u);
  ASSERT_TRUE(parser.Next(part));
  EXPECT_EQ(part.type, 21u);
  EXPECT_EQ(part.payload, (Bytes{'y', 'z'}));
  ASSERT_TRUE(parser.Next(part));
  EXPECT_EQ(part.type, 22u);
  EXPECT_FALSE(parser.Next(part));
}

TEST(UmpPartParser, WaitsForTheWholePayload)
{
  PartParser parser;
  Feed(parser, {21, 4, 1, 2});
  Part part;
  EXPECT_FALSE(parser.Next(part));
  EXPECT_EQ(parser.Pending(), 4u);
  Feed(parser, {3, 4});
  ASSERT_TRUE(parser.Next(part));
  EXPECT_EQ(part.payload, (Bytes{1, 2, 3, 4}));
}

TEST(UmpPartParser, WaitsForASplitVarint)
{
  PartParser parser;
  // Type 42, then a two-byte size of 70: 0x80 | (70 & 0x3F), 70 >> 6.
  Feed(parser, {42, 0x80 | 6});
  Part part;
  EXPECT_FALSE(parser.Next(part));
  Feed(parser, {1});
  EXPECT_FALSE(parser.Next(part));
  Feed(parser, Bytes(70, 0xAB));
  ASSERT_TRUE(parser.Next(part));
  EXPECT_EQ(part.type, 42u);
  EXPECT_EQ(part.payload.size(), 70u);
}

TEST(UmpPartParser, ReadsByteByByte)
{
  const Bytes stream{20, 2, 'h', 'i', 21, 1, 'm', 22, 0};
  PartParser parser;
  std::vector<uint32_t> types;
  Part part;
  for (uint8_t byte : stream)
  {
    parser.Feed(&byte, 1);
    while (parser.Next(part))
      types.push_back(part.type);
  }
  EXPECT_EQ(types, (std::vector<uint32_t>{20, 21, 22}));
  EXPECT_EQ(parser.Pending(), 0u);
}

TEST(UmpPartParser, ReadsPartsPastTheCompactionPoint)
{
  PartParser parser;
  const Bytes big(100 * 1024, 0x55);
  // Type 21 with a five-byte size.
  Bytes header{21, 0xF0, 0, 0, 0, 0};
  header[2] = static_cast<uint8_t>(big.size());
  header[3] = static_cast<uint8_t>(big.size() >> 8);
  header[4] = static_cast<uint8_t>(big.size() >> 16);
  for (int i = 0; i < 3; ++i)
  {
    Feed(parser, header);
    Feed(parser, big);
    Part part;
    ASSERT_TRUE(parser.Next(part));
    EXPECT_EQ(part.payload.size(), big.size());
  }
  EXPECT_EQ(parser.Pending(), 0u);
}
