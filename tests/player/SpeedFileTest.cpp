/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "player/SpeedFile.h"

#include <cstdio>
#include <fstream>

#include <gtest/gtest.h>

using namespace sabr::player;

namespace
{

/*! A file of its own for each test, gone afterwards. */
class PlayerSpeedFile : public testing::Test
{
protected:
  void TearDown() override { std::remove(m_path.c_str()); }

  void Write(const std::string& text) { std::ofstream(m_path) << text; }

  std::string m_path = testing::TempDir() + "sabr-speed-" +
                       testing::UnitTest::GetInstance()->current_test_info()->name();
};

} // namespace

TEST_F(PlayerSpeedFile, KeepsTheLastSpeed)
{
  const SpeedFile file(m_path);
  EXPECT_EQ(file.Load(), 0u);
  EXPECT_TRUE(file.Store(11250000));
  EXPECT_EQ(file.Load(), 11250000u);
  EXPECT_TRUE(file.Store(900));
  EXPECT_EQ(SpeedFile(m_path).Load(), 900u);
}

TEST_F(PlayerSpeedFile, ForgetsIt)
{
  const SpeedFile file(m_path);
  file.Forget();
  EXPECT_TRUE(file.Store(11250000));
  file.Forget();
  EXPECT_EQ(file.Load(), 0u);
}

TEST_F(PlayerSpeedFile, ADamagedFileIsNoSpeed)
{
  for (const char* text : {"", "fast", "-5", "99999999999999999999999", "20000000000"})
  {
    Write(text);
    EXPECT_EQ(SpeedFile(m_path).Load(), 0u) << text;
  }
}

TEST_F(PlayerSpeedFile, SaysWhenItCantBeWritten)
{
  EXPECT_FALSE(SpeedFile(m_path + "/no/such/folder").Store(1));
}
