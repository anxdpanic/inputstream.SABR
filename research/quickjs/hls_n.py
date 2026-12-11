# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 inputstream.sabr
"""Solves the n in a saved web_safari response's HLS manifest path (/n/<value>/) with the QuickJS
solver from n_solve.py, and writes a copy of the response with the solved manifest address.

Usage: python3 hls_n.py <qjs> <ejs dir> <ytcfg.json> <player-web_safari.json> <out.json>
"""
import json
import re
import sys
import time

import n_solve


def main():
    qjs, ejs_dir, ytcfg_path, player_path, out = sys.argv[1:6]
    with open(player_path) as handle:
        response = json.load(handle)
    master = response['streamingData']['hlsManifestUrl']
    challenge = re.search(r'/n/([^/]+)', master).group(1)
    script_url, player = n_solve.player_script(ytcfg_path)
    started = time.time()
    solved = n_solve.solve(qjs, ejs_dir, player, challenge, '.')
    print('n %s -> %s in %.1f s' % (challenge, solved, time.time() - started))
    response['streamingData']['hlsManifestUrl'] = master.replace('/n/%s/' % challenge, '/n/%s/' % solved)
    with open(out, 'w') as handle:
        json.dump(response, handle)


if __name__ == '__main__':
    main()
