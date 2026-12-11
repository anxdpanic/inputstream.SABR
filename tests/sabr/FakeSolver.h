/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include "sabr/NSolver.h"

namespace sabrtest
{

/*!
 * Stand-ins for yt-dlp-ejs with its shape: lib.min.js defines `lib`, core.min.js gets lib's parts through
 * require() and defines `jsc.default`. A "player" without "n()" has nothing to extract; an answer is the
 * challenge reversed, tagged with the prepared player.
 */
inline sabr::SolverScripts FakeSolverScripts()
{
  sabr::SolverScripts scripts;
  scripts.lib = "var lib = {lib: {meriyah: {parse: function (text) { return {text: text}; }}}};";
  scripts.core = R"JS(
var jsc = {default: function (input) {
  var parse = require('meriyah').parse;
  if (input.type === 'player') {
    if (parse(input.player).text.indexOf('n()') < 0)
      return {type: 'result', responses: [{type: 'error', error: 'Failed to extract n function'}]};
    return {type: 'result', responses: [{type: 'result', data: {}}], preprocessed_player: 'prepared:' + input.player};
  }
  var challenge = input.requests[0].challenges[0];
  var data = {};
  data[challenge] = challenge.split('').reverse().join('') + '@' + input.preprocessed_player;
  return {type: 'result', responses: [{type: 'result', data: data}]};
}};
)JS";
  return scripts;
}

} // namespace sabrtest
