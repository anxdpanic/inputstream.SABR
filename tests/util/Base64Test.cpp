/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "util/Base64.h"

#include <gtest/gtest.h>

using sabr::util::DecodeBase64;
using sabr::util::EncodeBase64;
using Bytes = std::vector<uint8_t>;

namespace
{
Bytes Decode(std::string_view text)
{
  Bytes out;
  EXPECT_TRUE(DecodeBase64(text, out)) << text;
  return out;
}

Bytes Text(std::string_view text)
{
  return Bytes(text.begin(), text.end());
}
} // namespace

TEST(Base64, DecodesPaddedText)
{
  EXPECT_EQ(Decode("TWFu"), Text("Man"));
  EXPECT_EQ(Decode("TWE="), Text("Ma"));
  EXPECT_EQ(Decode("TQ=="), Text("M"));
}

TEST(Base64, DecodesUnpaddedText)
{
  EXPECT_EQ(Decode("TWE"), Text("Ma"));
  EXPECT_EQ(Decode("TQ"), Text("M"));
}

TEST(Base64, DecodesBothAlphabets)
{
  EXPECT_EQ(Decode("-_8"), (Bytes{0xFB, 0xFF}));
  EXPECT_EQ(Decode("+/8="), (Bytes{0xFB, 0xFF}));
}

TEST(Base64, DecodesEmptyText)
{
  EXPECT_TRUE(Decode("").empty());
}

TEST(Base64, RejectsBadCharacters)
{
  Bytes out;
  EXPECT_FALSE(DecodeBase64("TW!u", out));
  EXPECT_FALSE(DecodeBase64("TW=u", out));
}

TEST(Base64, RejectsImpossibleLengths)
{
  Bytes out;
  EXPECT_FALSE(DecodeBase64("TWFuT", out));
  EXPECT_FALSE(DecodeBase64("TQ===", out));
}

TEST(Base64, EncodesWithPadding)
{
  EXPECT_EQ(EncodeBase64(Text("Man")), "TWFu");
  EXPECT_EQ(EncodeBase64(Text("Ma")), "TWE=");
  EXPECT_EQ(EncodeBase64(Text("M")), "TQ==");
  EXPECT_EQ(EncodeBase64({}), "");
}

TEST(Base64, EncodesInTheStandardAlphabet)
{
  EXPECT_EQ(EncodeBase64({0xFB, 0xFF}), "+/8=");
}

TEST(Base64, RoundTrips)
{
  Bytes all(256);
  for (size_t i = 0; i < all.size(); ++i)
    all[i] = static_cast<uint8_t>(i);
  EXPECT_EQ(Decode(EncodeBase64(all)), all);
}
