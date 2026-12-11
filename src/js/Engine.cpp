/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "Engine.h"

#include <quickjs.h>

namespace sabr::js
{

namespace
{

/*! A JavaScript value as text; empty when it can't be converted. */
std::string ToText(JSContext* context, JSValueConst value)
{
  size_t length = 0;
  const char* text = JS_ToCStringLen(context, &length, value);
  if (!text)
    return {};
  std::string out(text, length);
  JS_FreeCString(context, text);
  return out;
}

} // namespace

Engine::Engine(const Limits& limits) : m_timeout(limits.timeout)
{
  m_runtime = JS_NewRuntime();
  if (!m_runtime)
    return;
  JS_SetMemoryLimit(m_runtime, limits.memoryBytes);
  JS_SetMaxStackSize(m_runtime, limits.stackBytes);
  JS_SetInterruptHandler(m_runtime, &Engine::Interrupted, this);
  m_context = JS_NewContext(m_runtime);
}

Engine::~Engine()
{
  if (m_context)
    JS_FreeContext(m_context);
  if (m_runtime)
    JS_FreeRuntime(m_runtime);
}

bool Engine::Run(std::string_view source, std::string_view name, std::string& error)
{
  if (!m_context)
  {
    error = "no JavaScript engine";
    return false;
  }
  StartClock();
  // QuickJS reads the source up to a terminating NUL, which a string_view needn't have.
  const std::string script(source);
  const std::string file(name);
  JSValue value =
      JS_Eval(m_context, script.c_str(), script.size(), file.c_str(), JS_EVAL_TYPE_GLOBAL);
  const bool ran = !JS_IsException(value);
  if (!ran)
    error = TakeException();
  JS_FreeValue(m_context, value);
  return ran;
}

bool Engine::Call(std::string_view function,
                  std::string_view argument,
                  std::string& result,
                  std::string& error)
{
  if (!m_context)
  {
    error = "no JavaScript engine";
    return false;
  }
  StartClock();
  JSValue global = JS_GetGlobalObject(m_context);
  JSValue callee = JS_GetPropertyStr(m_context, global, std::string(function).c_str());
  JS_FreeValue(m_context, global);
  if (!JS_IsFunction(m_context, callee))
  {
    JS_FreeValue(m_context, callee);
    error = std::string(function) + " is not a function";
    return false;
  }
  JSValue input = JS_NewStringLen(m_context, argument.data(), argument.size());
  JSValue value = JS_Call(m_context, callee, JS_UNDEFINED, 1, &input);
  JS_FreeValue(m_context, input);
  JS_FreeValue(m_context, callee);
  const bool called = !JS_IsException(value);
  if (called)
    result = ToText(m_context, value);
  else
    error = TakeException();
  JS_FreeValue(m_context, value);
  return called;
}

int Engine::Interrupted(JSContext* /*context*/, void* opaque)
{
  const auto* engine = static_cast<const Engine*>(opaque);
  return std::chrono::steady_clock::now() > engine->m_deadline ? 1 : 0;
}

void Engine::StartClock()
{
  m_deadline = std::chrono::steady_clock::now() + m_timeout;
  // QuickJS measures stack use from where it was told the stack starts: here, on the calling thread.
  JS_UpdateStackTop(m_runtime);
}

std::string Engine::TakeException()
{
  JSValue exception = JS_GetException(m_context);
  std::string text = ToText(m_context, exception);
  if (JS_IsError(exception))
  {
    JSValue stack = JS_GetPropertyStr(m_context, exception, "stack");
    const std::string trace = ToText(m_context, stack);
    if (!trace.empty())
      text += "\n" + trace;
    JS_FreeValue(m_context, stack);
  }
  JS_FreeValue(m_context, exception);
  return text.empty() ? std::string("JavaScript exception") : text;
}

} // namespace sabr::js
