# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 inputstream.sabr
"""Reference check with yt-dlp (unpacked wheel, Node as its JS runtime for n): downloads the start of
format 140 through the web_safari client, without a PO token and with a minted one.

Usage: python -I ytdlp_ref.py <unpacked yt-dlp dir> <tokens.json> <video id> <none|token> <out dir>
"""
import json
import os
import sys

ytdlp_dir, tokens_path, video_id, mode, out_dir = sys.argv[1:6]
sys.path.insert(0, ytdlp_dir)
import yt_dlp  # noqa: E402

with open(tokens_path) as handle:
    minted = json.load(handle)

extractor_args = ['player_client=web_safari', 'player_skip=webpage',
                  'visitor_data=' + minted['visitor_data']]
if mode == 'token':
    extractor_args.append('po_token=web_safari.gvs+' + minted['tokens'][minted['visitor_data']])
else:
    extractor_args.append('fetch_pot=never')

args = ['-v', '--no-config', '--no-part', '--force-overwrites', '--js-runtimes', 'node',
        '--extractor-args', 'youtube:' + ';'.join(extractor_args),
        '-f', 'ba/b', '--test', '-o', os.path.join(out_dir, '%s-%s.m4a' % (video_id, mode)),
        'https://www.youtube.com/watch?v=' + video_id]
sys.exit(yt_dlp.main(args))
