# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 inputstream.sabr
"""Times yt-dlp-ejs in QuickJS with its preprocessed-player cache: one run that parses the player and
saves the preprocessed form, then a run that solves from the saved form.

Usage: python3 n_cached.py <qjs> <ejs dir> <ytcfg.json> <challenge>
"""
import json
import os
import subprocess
import sys
import time

import n_solve


def run(qjs, ejs_dir, data, name):
    script = name + '.js'
    with open(script, 'w', encoding='utf-8') as handle:
        handle.write(n_solve.SCRIPT.format(lib=n_solve.read(os.path.join(ejs_dir, 'lib.min.js')),
                                           core=n_solve.read(os.path.join(ejs_dir, 'core.min.js')),
                                           data=json.dumps(data)))
    started = time.time()
    output = json.loads(subprocess.check_output([qjs, '--script', script], text=True))
    return output, time.time() - started


def main():
    qjs, ejs_dir, ytcfg_path, challenge = sys.argv[1:5]
    _, player = n_solve.player_script(ytcfg_path)
    request = [{'type': 'n', 'challenges': [challenge]}]
    first, seconds = run(qjs, ejs_dir, {'type': 'player', 'player': player, 'output_preprocessed': True,
                                         'requests': request}, 'n-first')
    prepared = first['preprocessed_player']
    print('parse and solve: %.1f s -> %s; preprocessed %d KB'
          % (seconds, first['responses'][0]['data'][challenge], len(prepared) // 1024))
    second, seconds = run(qjs, ejs_dir, {'type': 'preprocessed', 'preprocessed_player': prepared,
                                          'requests': request}, 'n-second')
    print('from preprocessed: %.1f s -> %s' % (seconds, second['responses'][0]['data'][challenge]))


if __name__ == '__main__':
    main()
