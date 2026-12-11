/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "util/NParam.h"

#include <gtest/gtest.h>

using sabr::util::NOf;
using sabr::util::WithN;

TEST(UtilNParam, ReadsTheQuerysN)
{
  EXPECT_EQ(NOf("https://host/videoplayback?expire=1&n=Q0zlfBIBP8oJMAYjr&sparams=x"),
            "Q0zlfBIBP8oJMAYjr");
  EXPECT_EQ(NOf("https://host/videoplayback?n=abc"), "abc");
  EXPECT_EQ(NOf("https://host/videoplayback?a=1&n=abc#frag"), "abc");
}

TEST(UtilNParam, IgnoresNamesThatOnlyEndInN)
{
  EXPECT_EQ(NOf("https://host/videoplayback?sn=abc&nn=def"), "");
  EXPECT_EQ(NOf("https://host/videoplayback?sn=abc&n=def"), "def");
}

TEST(UtilNParam, ReadsAPathsN)
{
  EXPECT_EQ(NOf("https://manifest.googlevideo.com/api/manifest/hls_playlist/id/7/n/"
                "90mHvdx5Wj0k8xxlt/sparams/x"),
            "90mHvdx5Wj0k8xxlt");
  EXPECT_EQ(NOf("https://host/a/n/last"), "last");
}

TEST(UtilNParam, IsEmptyWithoutN)
{
  EXPECT_EQ(NOf("https://host/videoplayback?expire=1&sparams=x"), "");
  EXPECT_EQ(NOf("https://host/videoplayback"), "");
  EXPECT_EQ(NOf(""), "");
}

TEST(UtilNParam, ReplacesTheQuerysN)
{
  EXPECT_EQ(WithN("https://host/videoplayback?expire=1&n=abc&sparams=x", "XYZ1"),
            "https://host/videoplayback?expire=1&n=XYZ1&sparams=x");
  EXPECT_EQ(WithN("https://host/videoplayback?n=abc", "d"), "https://host/videoplayback?n=d");
}

TEST(UtilNParam, ReplacesAPathsN)
{
  EXPECT_EQ(WithN("https://host/hls/id/7/n/abc/sparams/x", "XYZ"),
            "https://host/hls/id/7/n/XYZ/sparams/x");
}

TEST(UtilNParam, LeavesAnAddressWithoutNUnchanged)
{
  EXPECT_EQ(WithN("https://host/videoplayback?expire=1", "XYZ"),
            "https://host/videoplayback?expire=1");
}
