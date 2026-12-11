/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "FakeSolver.h"
#include "SabrFakes.h"
#include "sabr/NResolver.h"

#include <cstdio>

#include <gtest/gtest.h>

using sabr::NResolver;
using sabr::PlayerCache;
using sabrtest::FakeSolverScripts;
using sabrtest::FakeTransport;

namespace
{

const std::string PLAYER =
    "https://www.youtube.com/s/player/b6fad11a/tv-player-ias-tcl.vflset/tv-player-ias-tcl.js";
const std::string ADDRESS = "https://rr1.googlevideo.com/videoplayback?expire=1&n=abc&sparams=x";

/*! An NResolver over a FakeTransport, keeping prepared players in googletest's temporary folder. */
class SabrNResolver : public ::testing::Test
{
protected:
  void SetUp() override { RemoveCacheFile(); }
  void TearDown() override { RemoveCacheFile(); }

  static void RemoveCacheFile()
  {
    std::remove((::testing::TempDir() + "tv-player-ias-tcl.js").c_str());
  }

  NResolver MakeResolver()
  {
    return NResolver(FakeSolverScripts(), PlayerCache(::testing::TempDir()), m_transport, PLAYER,
                     [this] { ++m_preparations; });
  }

  FakeTransport m_transport;
  int m_preparations = 0;
};

} // namespace

TEST_F(SabrNResolver, SolvesTheAddresssN)
{
  m_transport.getReplies.push_back("var x = n();");
  NResolver resolver = MakeResolver();
  std::string resolved;
  std::string error;
  ASSERT_TRUE(resolver.Resolve(ADDRESS, resolved, error)) << error;
  EXPECT_EQ(
      resolved,
      "https://rr1.googlevideo.com/videoplayback?expire=1&n=cba@prepared:var x = n();&sparams=x");
  ASSERT_EQ(m_transport.getUrls.size(), 1u);
  EXPECT_EQ(m_transport.getUrls[0], PLAYER);
  EXPECT_EQ(m_preparations, 1);
}

TEST_F(SabrNResolver, LeavesAnAddressWithoutNAlone)
{
  NResolver resolver = MakeResolver();
  std::string resolved;
  std::string error;
  ASSERT_TRUE(
      resolver.Resolve("https://rr1.googlevideo.com/videoplayback?expire=1", resolved, error));
  EXPECT_EQ(resolved, "https://rr1.googlevideo.com/videoplayback?expire=1");
  EXPECT_TRUE(m_transport.getUrls.empty());
}

TEST_F(SabrNResolver, PreparesThePlayerOnce)
{
  m_transport.getReplies.push_back("var x = n();");
  NResolver resolver = MakeResolver();
  std::string resolved;
  std::string error;
  ASSERT_TRUE(resolver.Resolve(ADDRESS, resolved, error));
  ASSERT_TRUE(resolver.Resolve("https://rr1.googlevideo.com/videoplayback?n=xyz", resolved, error));
  EXPECT_EQ(resolved, "https://rr1.googlevideo.com/videoplayback?n=zyx@prepared:var x = n();");
  EXPECT_EQ(m_transport.getUrls.size(), 1u);
  EXPECT_EQ(m_preparations, 1);
}

TEST_F(SabrNResolver, UsesAPlayerPreparedInAnEarlierPlayback)
{
  m_transport.getReplies.push_back("var x = n();");
  std::string resolved;
  std::string error;
  ASSERT_TRUE(MakeResolver().Resolve(ADDRESS, resolved, error));
  NResolver later = MakeResolver();
  ASSERT_TRUE(later.Resolve(ADDRESS, resolved, error)) << error;
  EXPECT_EQ(
      resolved,
      "https://rr1.googlevideo.com/videoplayback?expire=1&n=cba@prepared:var x = n();&sparams=x");
  EXPECT_EQ(m_transport.getUrls.size(), 1u);
  EXPECT_EQ(m_preparations, 1);
}

TEST_F(SabrNResolver, FailsWhenThePlayerCantBeFetched)
{
  NResolver resolver = MakeResolver();
  std::string resolved;
  std::string error;
  EXPECT_FALSE(resolver.Resolve(ADDRESS, resolved, error));
  EXPECT_FALSE(error.empty());
  EXPECT_EQ(m_preparations, 0);
}

TEST_F(SabrNResolver, FailsWhenThePlayerHasNoNComputation)
{
  m_transport.getReplies.push_back("var x = 1;");
  NResolver resolver = MakeResolver();
  std::string resolved;
  std::string error;
  EXPECT_FALSE(resolver.Resolve(ADDRESS, resolved, error));
  EXPECT_NE(error.find("Failed to extract n function"), std::string::npos) << error;
}
