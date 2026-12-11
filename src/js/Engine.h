/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include <chrono>
#include <cstddef>
#include <string>
#include <string_view>

struct JSRuntime;
struct JSContext;

namespace sabr::js
{

/*! \brief What a script may use: memory, JavaScript stack, and time per Run() or Call(). */
struct Limits
{
  size_t memoryBytes = size_t{384} << 20;
  size_t stackBytes = size_t{1} << 20;
  std::chrono::milliseconds timeout{std::chrono::minutes(3)};
};

/*!
 * \brief One QuickJS runtime and context: runs scripts, and calls their global functions on strings.
 *
 * Use it on one thread, whose native stack is larger than Limits::stackBytes (see util::RunWithStack).
 */
class Engine
{
public:
  explicit Engine(const Limits& limits = {});
  ~Engine();
  Engine(const Engine&) = delete;
  Engine& operator=(const Engine&) = delete;

  /*!
   * \brief Runs `source` as a global script named `name`.
   * \return false, with `error` set, on an exception, an exceeded limit, or when no engine could be made.
   */
  bool Run(std::string_view source, std::string_view name, std::string& error);

  /*!
   * \brief Calls the global function `function` with one string argument, and gives its result as a string.
   * \return false, with `error` set, when it isn't a function, it throws, or a limit is exceeded.
   */
  bool Call(std::string_view function,
            std::string_view argument,
            std::string& result,
            std::string& error);

private:
  static int Interrupted(JSContext* context, void* opaque);
  void StartClock();
  std::string TakeException();

  JSRuntime* m_runtime = nullptr;
  JSContext* m_context = nullptr;
  std::chrono::milliseconds m_timeout;
  std::chrono::steady_clock::time_point m_deadline;
};

} // namespace sabr::js
