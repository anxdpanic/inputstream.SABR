/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "FakeSolver.h"
#include "sabr/NSolver.h"

#include <gtest/gtest.h>

using sabr::PreparePlayer;
using sabr::SolveN;
using sabr::SolverScripts;
using sabrtest::FakeSolverScripts;

TEST(SabrNSolver, PreparesAPlayer)
{
  std::string preprocessed;
  std::string error;
  ASSERT_TRUE(PreparePlayer(FakeSolverScripts(), "var x = n();", preprocessed, error)) << error;
  EXPECT_EQ(preprocessed, "prepared:var x = n();");
}

TEST(SabrNSolver, ReportsAPlayerWithoutAnNComputation)
{
  std::string preprocessed;
  std::string error;
  EXPECT_FALSE(PreparePlayer(FakeSolverScripts(), "var x = 1;", preprocessed, error));
  EXPECT_NE(error.find("Failed to extract n function"), std::string::npos) << error;
}

TEST(SabrNSolver, SolvesAChallengeAgainstThePreparedPlayer)
{
  std::string answer;
  std::string error;
  ASSERT_TRUE(SolveN(FakeSolverScripts(), "prepared:p", "abc123", answer, error)) << error;
  EXPECT_EQ(answer, "321cba@prepared:p");
}

TEST(SabrNSolver, RefusesWhatIsNotAChallenge)
{
  std::string answer;
  std::string error;
  EXPECT_FALSE(SolveN(FakeSolverScripts(), "prepared:p", "", answer, error));
  EXPECT_FALSE(SolveN(FakeSolverScripts(), "prepared:p", "a\nb", answer, error));
}

TEST(SabrNSolver, ReportsBrokenSolverScripts)
{
  SolverScripts scripts = FakeSolverScripts();
  scripts.core = "var jsc = {default: function (";
  std::string preprocessed;
  std::string error;
  EXPECT_FALSE(PreparePlayer(scripts, "var x = n();", preprocessed, error));
  EXPECT_NE(error.find("SyntaxError"), std::string::npos) << error;
}
