# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 inputstream.sabr
"""One SABR request to a saved MWEB response's address, with and without the minted PO token, to
see what googlevideo answers. Builds the request as research/kodi_probe.py does, adding the token
(streamer_context field 2). Uses research/ump.py, from this folder or the one above.

Usage: python3 sabr_probe.py <player-mweb.json> <tokens.json> [player time ms] [solved|drop-n] [pot]
"solved" reads the address with n solved from sabr-solved.txt (see n_solve.py).
"""
import base64
import json
import os
import re
import sys
import time
import urllib.error
import urllib.request

sys.path.append(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import ump  # noqa: E402

# The client the saved response came from: CLIENT=mweb (default) or tv.
CLIENTS = {
    'mweb': (2, '2.20261210.01.00', 'Mozilla/5.0 (iPhone; CPU iPhone OS 18_5 like Mac OS X) AppleWebKit/605.1.15 '
                                    '(KHTML, like Gecko) Version/18.5 Mobile/15E148 Safari/604.1'),
    'tv': (7, '7.20260707.07.00', 'Mozilla/5.0 (ChromiumStylePlatform) Cobalt/25.lts.30.1034943-gold (unlike Gecko), '
                                  'Unknown_TV_Unknown_0/Unknown (Unknown, Unknown)'),
}
CLIENT_ID, CLIENT_VERSION, UA = CLIENTS[os.environ.get('CLIENT', 'mweb')]
SABR_FLAGS = '&rn=1&ump=1&srfvp=1&alr=yes'


def varint(n):
    out = bytearray()
    while True:
        byte = n & 0x7F
        n >>= 7
        if not n:
            out.append(byte)
            return bytes(out)
        out.append(byte | 0x80)


def field_varint(number, value):
    return varint(number << 3) + varint(value)


def field_bytes(number, value):
    if isinstance(value, str):
        value = value.encode('utf-8')
    return varint(number << 3 | 2) + varint(len(value)) + value


def format_id(fmt):
    body = field_varint(1, fmt['itag'])
    if fmt.get('lastModified'):
        body += field_varint(2, int(fmt['lastModified']))
    if fmt.get('xtags'):
        body += field_bytes(3, fmt['xtags'])
    return body


def abr_request(ustreamer, audio, video, player_time_ms, po_token):
    state = (field_varint(28, player_time_ms) + field_varint(40, 1)
             + field_varint(18, 1280) + field_varint(19, 720) + field_varint(21, 0))
    client_info = field_varint(16, CLIENT_ID) + field_bytes(17, CLIENT_VERSION)
    context = field_bytes(1, client_info) + (field_bytes(2, po_token) if po_token else b'')
    return (field_bytes(1, state) + field_varint(4, player_time_ms) + field_bytes(5, ustreamer)
            + field_bytes(16, format_id(audio)) + field_bytes(17, format_id(video))
            + field_bytes(19, context))


def websafe_bytes(token):
    return base64.urlsafe_b64decode(token + '=' * (-len(token) % 4))


def post(url, body, origin):
    headers = {'Content-Type': 'application/x-protobuf', 'Accept-Encoding': 'identity', 'User-Agent': UA}
    if origin:
        headers.update({'Origin': 'https://m.youtube.com', 'Referer': 'https://m.youtube.com/'})
    started = time.time()
    try:
        with urllib.request.urlopen(urllib.request.Request(url, data=body, headers=headers), timeout=60) as reply:
            return reply.status, reply.read(), time.time() - started
    except urllib.error.HTTPError as exc:
        return exc.code, exc.read() or b'', time.time() - started


def outcome(data):
    """Stream protection status and media bytes from a UMP reply."""
    sps, media = None, 0
    for kind, payload in ump.parts(data):
        if kind == 58:
            sps = payload[1] if len(payload) > 1 else None
        elif kind == 21:
            media += len(payload) - 1
    return 'sps=%s media=%d' % (sps, media)


def main():
    with open(sys.argv[1]) as handle:
        response = json.load(handle)
    with open(sys.argv[2]) as handle:
        minted = json.load(handle)
    player_time = int(sys.argv[3]) if len(sys.argv) > 3 else 0
    token = websafe_bytes(minted['tokens'][minted['visitor_data']])
    formats = response['streamingData']['adaptiveFormats']
    audio = next(f for f in formats if f['itag'] == 140)
    video = next(f for f in formats if f['itag'] == 134)
    config = base64.urlsafe_b64decode(
        response['playerConfig']['mediaCommonConfig']['mediaUstreamerRequestConfig']['videoPlaybackUstreamerConfig']
        + '==')
    url = response['streamingData']['serverAbrStreamingUrl'] + SABR_FLAGS
    if len(sys.argv) > 4 and sys.argv[4] == 'solved':
        with open('sabr-solved.txt') as handle:
            url = handle.read().strip() + SABR_FLAGS
        print('n solved')
    if len(sys.argv) > 5 and sys.argv[5] == 'pot':
        url += '&pot=' + minted['tokens'][minted['visitor_data']]
        print('pot in address')
    if len(sys.argv) > 4 and sys.argv[4] == 'drop-n':
        url = re.sub(r'&n=[^&]*', '', url)
        print('n removed')
    print('integrity token length:', minted.get('it_length'))
    for label, po_token in (('token', token), ('no token', None)):
        for origin in (True, False):
            status, data, seconds = post(url, abr_request(config, audio, video, player_time, po_token), origin)
            print('%-8s origin=%-5s HTTP %d %.1fs %d bytes %s' % (
                label, origin, status, seconds, len(data), outcome(data) if status == 200 else ''))


if __name__ == '__main__':
    main()
