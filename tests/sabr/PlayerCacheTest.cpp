/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "sabr/PlayerCache.h"

#include <cstdio>

#include <gtest/gtest.h>

using sabr::PlayerCache;
using sabr::PlayerVariant;
using sabr::PlayerVersion;

namespace
{

const std::string TV =
    "https://www.youtube.com/s/player/b6fad11a/tv-player-ias-tcl.vflset/tv-player-ias-tcl.js";
const std::string TV_NEXT =
    "https://www.youtube.com/s/player/c7aa0f12/tv-player-ias-tcl.vflset/tv-player-ias-tcl.js";
const std::string WEB =
    "https://www.youtube.com/s/player/b6fad11a/player_es6_tcl.vflset/en_US/base.js";

/*! A PlayerCache in googletest's temporary folder, with the files it may write removed. */
class SabrPlayerCache : public ::testing::Test
{
protected:
  void SetUp() override { RemoveFiles(); }
  void TearDown() override { RemoveFiles(); }

  static void RemoveFiles()
  {
    std::remove((::testing::TempDir() + "tv-player-ias-tcl.js").c_str());
    std::remove((::testing::TempDir() + "base.js").c_str());
  }

  PlayerCache m_cache{::testing::TempDir()};
};

} // namespace

TEST(SabrPlayerAddress, ReadsTheVersion)
{
  EXPECT_EQ(PlayerVersion(TV), "b6fad11a");
  EXPECT_EQ(PlayerVersion(WEB), "b6fad11a");
  EXPECT_EQ(PlayerVersion("https://www.youtube.com/tv"), "");
}

TEST(SabrPlayerAddress, ReadsTheVariant)
{
  EXPECT_EQ(PlayerVariant(TV), "tv-player-ias-tcl");
  EXPECT_EQ(PlayerVariant(WEB), "base");
  EXPECT_EQ(PlayerVariant(WEB + "?x=1"), "base");
  EXPECT_EQ(PlayerVariant("https://www.youtube.com/s/player/b6fad11a/"), "");
  EXPECT_EQ(PlayerVariant("https://host/s/player/1/we%2Fird.js"), "");
}

TEST_F(SabrPlayerCache, KeepsAPreparedPlayer)
{
  ASSERT_TRUE(m_cache.Store(TV, "prepared tv\nsecond line"));
  std::string preprocessed;
  ASSERT_TRUE(m_cache.Load(TV, preprocessed));
  EXPECT_EQ(preprocessed, "prepared tv\nsecond line");
}

TEST_F(SabrPlayerCache, KeepsEachVariantApart)
{
  ASSERT_TRUE(m_cache.Store(TV, "tv"));
  ASSERT_TRUE(m_cache.Store(WEB, "web"));
  std::string preprocessed;
  ASSERT_TRUE(m_cache.Load(TV, preprocessed));
  EXPECT_EQ(preprocessed, "tv");
  ASSERT_TRUE(m_cache.Load(WEB, preprocessed));
  EXPECT_EQ(preprocessed, "web");
}

TEST_F(SabrPlayerCache, HasNothingForAnotherVersion)
{
  ASSERT_TRUE(m_cache.Store(TV, "old"));
  std::string preprocessed;
  EXPECT_FALSE(m_cache.Load(TV_NEXT, preprocessed));
  ASSERT_TRUE(m_cache.Store(TV_NEXT, "new"));
  EXPECT_FALSE(m_cache.Load(TV, preprocessed));
  ASSERT_TRUE(m_cache.Load(TV_NEXT, preprocessed));
  EXPECT_EQ(preprocessed, "new");
}

TEST_F(SabrPlayerCache, HasNothingWhenEmpty)
{
  std::string preprocessed;
  EXPECT_FALSE(m_cache.Load(TV, preprocessed));
}

TEST(SabrPlayerCacheAddress, RefusesAnAddressWithoutVersionOrVariant)
{
  PlayerCache cache(::testing::TempDir());
  EXPECT_FALSE(cache.Store("https://www.youtube.com/tv", "x"));
  std::string preprocessed;
  EXPECT_FALSE(cache.Load("https://www.youtube.com/tv", preprocessed));
}
