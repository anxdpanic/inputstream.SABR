# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 inputstream.sabr
"""Tests a minted PO token on a web_safari HLS stream: fetches the master manifest, the first
variant playlist and its first segment, with and without the token in the manifest path
(/pot/<token>, as yt-dlp does).

Usage: python3 hls_check.py <player-web_safari.json> <tokens.json>
"""
import json
import sys
import urllib.error
import urllib.request

UA = ('Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7) AppleWebKit/605.1.15 '
      '(KHTML, like Gecko) Version/15.5 Safari/605.1.15,gzip(gfe)')


def get(url, limit=None):
    headers = {'User-Agent': UA, 'Origin': 'https://www.youtube.com', 'Referer': 'https://www.youtube.com/'}
    if limit:
        headers['Range'] = 'bytes=0-%d' % (limit - 1)
    try:
        with urllib.request.urlopen(urllib.request.Request(url, headers=headers), timeout=30) as reply:
            return reply.status, reply.read()
    except urllib.error.HTTPError as exc:
        return exc.code, b''


def first_uri(playlist):
    return next(line for line in playlist.decode().splitlines() if line and not line.startswith('#'))


def walk(master_url):
    status, master = get(master_url)
    steps = ['master %d' % status]
    if status != 200:
        return steps
    status, variant = get(first_uri(master))
    steps.append('playlist %d' % status)
    if status != 200:
        return steps
    status, segment = get(first_uri(variant), 65536)
    steps.append('segment %d (%d bytes)' % (status, len(segment)))
    return steps


def main():
    with open(sys.argv[1]) as handle:
        response = json.load(handle)
    with open(sys.argv[2]) as handle:
        minted = json.load(handle)
    token = minted['tokens'][minted['visitor_data']]
    master = response['streamingData']['hlsManifestUrl'].rstrip('/')
    print('integrity token length:', minted.get('it_length'))
    print('with token:   ', ', '.join(walk(master + '/pot/' + token)))
    print('without token:', ', '.join(walk(master)))


if __name__ == '__main__':
    main()
