/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "util/RunWithStack.h"

#include <thread>

#include <gtest/gtest.h>

using sabr::util::RunWithStack;

namespace
{

/*! Recurses `depth` times with a few KB of locals per call; returns a value the compiler can't fold. */
int Recurse(int depth)
{
  volatile char locals[4096];
  locals[0] = static_cast<char>(depth);
  return depth == 0 ? 0 : Recurse(depth - 1) + (locals[0] - static_cast<char>(depth));
}

} // namespace

TEST(RunWithStack, RunsTheJobOnAnotherThreadAndWaits)
{
  std::thread::id ranOn;
  ASSERT_TRUE(RunWithStack(size_t{1} << 20, [&] { ranOn = std::this_thread::get_id(); }));
  EXPECT_NE(ranOn, std::thread::id());
  EXPECT_NE(ranOn, std::this_thread::get_id());
}

TEST(RunWithStack, GivesTheStackAsked)
{
  // About 4 MB of stack: more than a default thread stack on macOS, Android or Windows.
  int result = -1;
  ASSERT_TRUE(RunWithStack(size_t{16} << 20, [&] { result = Recurse(1000); }));
  EXPECT_EQ(result, 0);
}
