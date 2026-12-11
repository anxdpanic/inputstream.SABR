# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 inputstream.sabr
"""Profiles yt-dlp-ejs's first (uncached) n solve in QuickJS: time in meriyah's parse, astring's generate
and the rest, by wrapping the libraries the solver gets through require().

Usage: python3 n_profile.py <qjs> <ejs dir> <ytcfg.json> <challenge> [extra qjs args...]
"""
import json
import os
import subprocess
import sys
import time

import n_solve

SCRIPT = '''{lib}
const timings = {{}};
function timed(name, fn) {{
  return function () {{
    const started = Date.now();
    try {{ return fn.apply(this, arguments); }}
    finally {{ timings[name] = (timings[name] || 0) + Date.now() - started; }}
  }};
}}
const libs = (lib?.lib ?? lib);
const wrapped = {{
  meriyah: {{ parse: timed('meriyah.parse', libs.meriyah.parse) }},
  astring: {{ generate: timed('astring.generate', libs.astring.generate) }},
}};
function require(name) {{ return wrapped[name]; }}
if (typeof structuredClone !== "function") {{
  function structuredClone(x) {{ return JSON.parse(JSON.stringify(x)); }}
}}
{core}
const started = Date.now();
const output = jsc.default({data});
timings.total = Date.now() - started;
console.log(JSON.stringify({{ timings, answer: output.responses[0] }}));
'''


def main():
    qjs, ejs_dir, ytcfg_path, challenge = sys.argv[1:5]
    extra = sys.argv[5:]
    _, player = n_solve.player_script(ytcfg_path)
    data = {'type': 'player', 'player': player, 'output_preprocessed': False,
            'requests': [{'type': 'n', 'challenges': [challenge]}]}
    with open('n-profile.js', 'w', encoding='utf-8') as handle:
        handle.write(SCRIPT.format(lib=n_solve.read(os.path.join(ejs_dir, 'lib.min.js')),
                                   core=n_solve.read(os.path.join(ejs_dir, 'core.min.js')),
                                   data=json.dumps(data)))
    started = time.time()
    output = subprocess.check_output([qjs] + extra + ['--script', 'n-profile.js'], text=True)
    print('wall %.1f s, args %s: %s' % (time.time() - started, extra or 'none', output.strip()))


if __name__ == '__main__':
    main()
