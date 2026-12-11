# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 inputstream.sabr
"""Walks an HLS manifest address to its first segment, printing each status, with plain headers and
with Range/Origin added. Usage: python3 hls_walk.py <manifest address file>"""
import sys
import urllib.error
import urllib.request

UA = ('Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7) AppleWebKit/605.1.15 '
      '(KHTML, like Gecko) Version/15.5 Safari/605.1.15,gzip(gfe)')


def get(url, extra):
    headers = dict({'User-Agent': UA}, **extra)
    try:
        with urllib.request.urlopen(urllib.request.Request(url, headers=headers), timeout=30) as reply:
            return reply.status, reply.read()
    except urllib.error.HTTPError as exc:
        return exc.code, b''


def first_uri(text):
    return next(line for line in text.decode().splitlines() if line and not line.startswith('#'))


def walk(url, extra):
    status, body = get(url, {})
    steps = ['playlist %d' % status]
    if status == 200 and b'#EXT-X-STREAM-INF' in body:
        status, body = get(first_uri(body), {})
        steps.append('variant %d' % status)
    if status == 200:
        status, segment = get(first_uri(body), extra)
        steps.append('segment %d (%d bytes)' % (status, len(segment)))
    return ', '.join(steps)


def main():
    with open(sys.argv[1]) as handle:
        url = handle.read().strip()
    print('plain:       ', walk(url, {}))
    print('range:       ', walk(url, {'Range': 'bytes=0-65535'}))
    print('origin:      ', walk(url, {'Origin': 'https://www.youtube.com', 'Referer': 'https://www.youtube.com/'}))


if __name__ == '__main__':
    main()
