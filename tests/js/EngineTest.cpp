/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "js/Engine.h"
#include "util/RunWithStack.h"

#include <gtest/gtest.h>

using sabr::js::Engine;
using sabr::js::Limits;

TEST(JsEngine, CallsAFunctionAScriptDefined)
{
  Engine engine;
  std::string error;
  ASSERT_TRUE(
      engine.Run("function shout(text) { return text.toUpperCase() + '!'; }", "test.js", error));
  std::string result;
  ASSERT_TRUE(engine.Call("shout", "hello", result, error)) << error;
  EXPECT_EQ(result, "HELLO!");
}

TEST(JsEngine, KeepsStateBetweenCalls)
{
  Engine engine;
  std::string error;
  ASSERT_TRUE(
      engine.Run("var count = 0; function next() { return String(++count); }", "test.js", error));
  std::string result;
  ASSERT_TRUE(engine.Call("next", "", result, error));
  ASSERT_TRUE(engine.Call("next", "", result, error));
  EXPECT_EQ(result, "2");
}

TEST(JsEngine, ReportsAThrownError)
{
  Engine engine;
  std::string error;
  EXPECT_FALSE(engine.Run("throw new TypeError('bad input');", "test.js", error));
  EXPECT_NE(error.find("TypeError: bad input"), std::string::npos) << error;
}

TEST(JsEngine, ReportsASyntaxError)
{
  Engine engine;
  std::string error;
  EXPECT_FALSE(engine.Run("function (", "test.js", error));
  EXPECT_NE(error.find("SyntaxError"), std::string::npos) << error;
}

TEST(JsEngine, RefusesToCallWhatIsNotAFunction)
{
  Engine engine;
  std::string error;
  ASSERT_TRUE(engine.Run("var value = 1;", "test.js", error));
  std::string result;
  EXPECT_FALSE(engine.Call("value", "", result, error));
  EXPECT_FALSE(engine.Call("missing", "", result, error));
}

TEST(JsEngine, StopsAScriptThatRunsTooLong)
{
  Limits limits;
  limits.timeout = std::chrono::milliseconds(200);
  Engine engine(limits);
  std::string error;
  EXPECT_FALSE(engine.Run("for (;;) {}", "test.js", error));
  EXPECT_NE(error.find("interrupted"), std::string::npos) << error;
}

TEST(JsEngine, StopsAScriptThatUsesTooMuchMemory)
{
  Limits limits;
  limits.memoryBytes = size_t{8} << 20;
  Engine engine(limits);
  std::string error;
  EXPECT_FALSE(engine.Run("var keep = []; for (;;) keep.push('x'.repeat(1 << 16) + keep.length);",
                          "test.js", error));
}

TEST(JsEngine, StopsRecursionPastItsStackLimit)
{
  Engine engine;
  std::string error;
  EXPECT_FALSE(
      engine.Run("function deep(n) { return deep(n + 1) + 1; } deep(0);", "test.js", error));
  EXPECT_NE(error.find("stack"), std::string::npos) << error;
}

TEST(JsEngine, RecursesDeeplyOnALargeStack)
{
  std::string result;
  std::string error;
  const bool ran = sabr::util::RunWithStack(
      size_t{16} << 20,
      [&]
      {
        Limits limits;
        limits.stackBytes = size_t{8} << 20;
        Engine engine(limits);
        const char* script = "function depth(n) { return n ? depth(n - 1) + 1 : 0; }\n"
                             "function measure(text) { return String(depth(Number(text))); }";
        if (engine.Run(script, "test.js", error))
          engine.Call("measure", "5000", result, error);
      });
  ASSERT_TRUE(ran);
  EXPECT_EQ(result, "5000") << error;
}
