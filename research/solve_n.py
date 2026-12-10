#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 plugin.video.youtube
"""Diagnostic only, never part of the add-on: solve the n value of a saved tv_history answer's itag 140 address
with yt-dlp's solver (yt-dlp-ejs on deno), and print 'label address' lines to fetch from the device that made
the answer: the Android control, the address with n as given, and with n solved. Log lines go to stderr.

Needs a copy of yt-dlp and yt-dlp-ejs (pip install --target DIR yt-dlp yt-dlp-ejs) and deno on PATH.

Usage: python research/solve_n.py YTDLP_DIR OUTPUT_FOLDER_OF_run_probe.sh > urls.txt
"""
import json
import os
import sys
import urllib.parse

FALLBACK_PLAYER = 'https://www.youtube.com/s/player/98ec7f09/tv-player-ias.vflset/tv-player-ias.js'


def audio_address(folder, client):
    """The itag 140 address of a saved answer, and the answer."""
    with open(os.path.join(folder, 'player_%s.json' % client)) as handle:
        answer = json.load(handle)
    return next(f['url'] for f in answer['streamingData']['adaptiveFormats'] if f.get('itag') == 140), answer


def solve(ytdlp_dir, player_url, n, video_id):
    """n solved by yt-dlp's challenge solver."""
    sys.path.insert(0, ytdlp_dir)
    from yt_dlp import YoutubeDL
    from yt_dlp.extractor.youtube.jsc.provider import JsChallengeRequest, JsChallengeType, NChallengeInput
    ie = YoutubeDL({'quiet': True, 'js_runtimes': {'deno': {}}}).get_info_extractor('Youtube')
    ie._real_initialize()
    request = JsChallengeRequest(JsChallengeType.N, NChallengeInput(player_url, [n]), video_id)
    return next(iter(ie._jsc_director.bulk_solve([request])))[1].output.results[n]


def with_n(address, n):
    parts = urllib.parse.urlsplit(address)
    query = urllib.parse.parse_qs(parts.query)
    query['n'] = [n]
    return urllib.parse.urlunsplit(parts._replace(query=urllib.parse.urlencode(query, doseq=True)))


def main(ytdlp_dir, folder):
    with open(os.path.join(folder, 'probe.json')) as handle:
        player_url = json.load(handle).get('player_url') or FALLBACK_PLAYER
    android, _ = audio_address(folder, 'android')
    samsung, answer = audio_address(folder, 'tv_history')
    n = urllib.parse.parse_qs(urllib.parse.urlsplit(samsung).query)['n'][0]
    solved = solve(ytdlp_dir, player_url, n, answer['videoDetails']['videoId'])
    print('player %s\nn %s -> %s' % (player_url, n, solved), file=sys.stderr)
    print('android', android)
    print('samsung_as_given', samsung)
    print('samsung_solved', with_n(samsung, solved))


if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2])
