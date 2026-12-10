/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "util/Query.h"

#include <gtest/gtest.h>

using namespace sabr::util;
using Values = std::map<std::string, std::string>;

TEST(Query, ReadsPairs)
{
  Values values;
  ASSERT_TRUE(ParseQuery("expire=1796929765&ei=haQa&id=o-AH", values));
  EXPECT_EQ(values, (Values{{"expire", "1796929765"}, {"ei", "haQa"}, {"id", "o-AH"}}));
}

TEST(Query, PercentDecodesNamesAndValues)
{
  Values values;
  ASSERT_TRUE(ParseQuery("url=https%3A%2F%2Fexample.com%2Fv%3Fa%3D1%26b%3D2&na%6De=x", values));
  EXPECT_EQ(values.at("url"), "https://example.com/v?a=1&b=2");
  EXPECT_EQ(values.at("name"), "x");
}

TEST(Query, KeepsTheFirstOfRepeatedNamesAndEmptyValues)
{
  Values values;
  ASSERT_TRUE(ParseQuery("a=1&a=2&flag&&b=", values));
  EXPECT_EQ(values, (Values{{"a", "1"}, {"flag", ""}, {"b", ""}}));
}

TEST(Query, RejectsBrokenEncoding)
{
  Values values;
  EXPECT_FALSE(ParseQuery("a=%zz", values));
}

TEST(Query, FindsAUrlsQuery)
{
  EXPECT_EQ(QueryOf("https://host/videoplayback?expire=1&id=2#frag"), "expire=1&id=2");
  EXPECT_EQ(QueryOf("https://host/videoplayback"), "");
}
