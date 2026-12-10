/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "util/PercentDecode.h"

#include <gtest/gtest.h>

using sabr::util::PercentDecode;

namespace
{
std::string Decode(std::string_view text)
{
  std::string out;
  EXPECT_TRUE(PercentDecode(text, out)) << text;
  return out;
}
} // namespace

TEST(PercentDecode, DecodesEscapes)
{
  EXPECT_EQ(Decode("English%20%28United%20States%29%20original"),
            "English (United States) original");
  EXPECT_EQ(Decode("a%2Cb%7cc"), "a,b|c");
}

TEST(PercentDecode, DecodesUtf8Bytes)
{
  EXPECT_EQ(Decode("Espa%C3%B1ol"), "Espa\xc3\xb1ol");
}

TEST(PercentDecode, LeavesPlainTextAndPlus)
{
  EXPECT_EQ(Decode("plain+text"), "plain+text");
  EXPECT_EQ(Decode(""), "");
}

TEST(PercentDecode, RejectsBrokenEscapes)
{
  std::string out;
  EXPECT_FALSE(PercentDecode("50%", out));
  EXPECT_FALSE(PercentDecode("%2", out));
  EXPECT_FALSE(PercentDecode("%zz", out));
}
