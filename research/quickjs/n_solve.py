# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 inputstream.sabr
"""Solves the n parameter of a saved player response's SABR address with yt-dlp-ejs's solver
running in QuickJS, and writes the address with n replaced.

Usage: python3 n_solve.py <qjs> <ejs dir with core.min.js and lib.min.js> <ytcfg.json> <player.json> <out.txt>
"""
import json
import os
import re
import subprocess
import sys
import time
import urllib.parse
import urllib.request

SCRIPT = '''{lib}
function require(name) {{
  const result = (lib?.lib ?? lib)[name];
  if (!result) throw `Missing library: ${{name}}`;
  return result;
}}
if (typeof structuredClone !== "function") {{
  function structuredClone(x) {{ return JSON.parse(JSON.stringify(x)); }}
}}
{core}
console.log(JSON.stringify(jsc.default({data})));
'''


def read(path):
    with open(path, encoding='utf-8') as handle:
        return handle.read()


def player_script(source):
    """The player script: from a ytcfg.json's PLAYER_JS_URL, or from a .txt file holding its address."""
    if source.endswith('.txt'):
        url = read(source).strip()
    else:
        url = 'https://www.youtube.com' + json.loads(read(source))['PLAYER_JS_URL']
    with urllib.request.urlopen(url, timeout=30) as reply:
        return url, reply.read().decode('utf-8')


def solve(qjs, ejs_dir, player, challenge, workdir):
    data = {'type': 'player', 'player': player, 'output_preprocessed': False,
            'requests': [{'type': 'n', 'challenges': [challenge]}]}
    script = os.path.join(workdir, 'n-solve.js')
    with open(script, 'w', encoding='utf-8') as handle:
        handle.write(SCRIPT.format(lib=read(os.path.join(ejs_dir, 'lib.min.js')),
                                   core=read(os.path.join(ejs_dir, 'core.min.js')),
                                   data=json.dumps(data)))
    output = json.loads(subprocess.check_output([qjs, '--script', script], text=True))
    response = output['responses'][0]
    if response['type'] != 'result':
        raise RuntimeError(response.get('error'))
    return response['data'][challenge]


def main():
    qjs, ejs_dir, ytcfg_path, player_path, out = sys.argv[1:6]
    url = json.loads(read(player_path))['streamingData']['serverAbrStreamingUrl']
    challenge = urllib.parse.parse_qs(urllib.parse.urlsplit(url).query)['n'][0]
    script_url, player = player_script(ytcfg_path)
    started = time.time()
    solved = solve(qjs, ejs_dir, player, challenge, os.path.dirname(out) or '.')
    print('player %s, n %s -> %s in %.1f s' % (script_url.split('/')[3], challenge, solved, time.time() - started))
    with open(out, 'w') as handle:
        handle.write(re.sub(r'([?&]n=)[^&]*', lambda m: m.group(1) + urllib.parse.quote(solved, safe=''), url))


if __name__ == '__main__':
    main()
