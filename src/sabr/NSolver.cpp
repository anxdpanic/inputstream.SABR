/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "NSolver.h"

#include "js/Engine.h"
#include "util/RunWithStack.h"

namespace sabr
{

namespace
{

/*! The solver's thread stack, and the JavaScript share of it: its parser recurses deeply. */
constexpr size_t SOLVER_THREAD_STACK = size_t{16} << 20;
constexpr size_t SOLVER_JS_STACK = size_t{8} << 20;

/*! Run between lib.min.js and core.min.js: how core finds lib's parts, as yt-dlp's own runner does it. */
const char* const PRELUDE = R"JS(
function require(name) {
  var parts = lib && lib.lib ? lib.lib : lib;
  var found = parts[name];
  if (!found)
    throw new Error('Missing library: ' + name);
  return found;
}
if (typeof structuredClone !== 'function')
  globalThis.structuredClone = function (value) { return JSON.parse(JSON.stringify(value)); };
)JS";

/*! Run after core.min.js: the two calls this file makes, each on a single string. */
const char* const API = R"JS(
function sabrResponse(output) {
  if (output.type !== 'result')
    throw new Error(output.error);
  var response = output.responses[0];
  if (response.type !== 'result')
    throw new Error(response.error);
  return response.data;
}
function sabrPrepare(player) {
  var output = jsc.default({type: 'player', player: player, output_preprocessed: true,
                            requests: [{type: 'n', challenges: ['sabrcheck']}]});
  sabrResponse(output);
  if (!output.preprocessed_player)
    throw new Error('the solver gave no preprocessed player');
  return output.preprocessed_player;
}
function sabrSolve(input) {
  var newline = input.indexOf('\n');
  var challenge = input.slice(0, newline);
  var data = sabrResponse(jsc.default({type: 'preprocessed', preprocessed_player: input.slice(newline + 1),
                                       requests: [{type: 'n', challenges: [challenge]}]}));
  var answer = data[challenge];
  if (typeof answer !== 'string' || !answer)
    throw new Error('the solver gave no answer');
  return answer;
}
)JS";

/*! Loads yt-dlp-ejs and the API into an engine. */
bool LoadSolver(js::Engine& engine, const SolverScripts& scripts, std::string& error)
{
  return engine.Run(scripts.lib, "lib.min.js", error) && engine.Run(PRELUDE, "prelude.js", error) &&
         engine.Run(scripts.core, "core.min.js", error) && engine.Run(API, "api.js", error);
}

/*! Calls one of the API's functions in a fresh engine, on a thread with room for the parser. */
bool CallSolver(const SolverScripts& scripts,
                const char* function,
                const std::string& argument,
                std::string& result,
                std::string& error)
{
  bool called = false;
  const bool ran = util::RunWithStack(SOLVER_THREAD_STACK,
                                      [&]
                                      {
                                        js::Limits limits;
                                        limits.stackBytes = SOLVER_JS_STACK;
                                        js::Engine engine(limits);
                                        called = LoadSolver(engine, scripts, error) &&
                                                 engine.Call(function, argument, result, error);
                                      });
  if (!ran)
    error = "the solver's thread couldn't start";
  return ran && called;
}

} // namespace

bool PreparePlayer(const SolverScripts& scripts,
                   const std::string& player,
                   std::string& preprocessed,
                   std::string& error)
{
  return CallSolver(scripts, "sabrPrepare", player, preprocessed, error);
}

bool SolveN(const SolverScripts& scripts,
            const std::string& preprocessed,
            const std::string& challenge,
            std::string& answer,
            std::string& error)
{
  if (challenge.empty() || challenge.find('\n') != std::string::npos)
  {
    error = "not an n challenge";
    return false;
  }
  return CallSolver(scripts, "sabrSolve", challenge + "\n" + preprocessed, answer, error);
}

} // namespace sabr
