# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 plugin.video.youtube
"""Run inside Kodi with the add-on installed (and signed in): what each player client offers, and whether a
SABR request to it works.

For one public video it asks for the player answer of:
  - tv, signed in (SABR only),
  - tv_history, signed in, with the TV player's signatureTimestamp (direct addresses carrying n),
  - each of the add-on's playback clients, signed out.
For each answer with a serverAbrStreamingUrl it sends one SABR request (protobuf VideoPlaybackAbrRequest)
for the first seconds of an audio format, with no n transform and no PO token.

Writes to /tmp/sabr: probe.json (per client: playability, SABR address and its sparams, whether n is
present, direct formats, the SABR request's result), player_<client>.json (each answer) and
reply_<client>.bin (each raw SABR reply, see ump.py). Reads only: nothing in Kodi or the add-on changes.

Usage (on the device): kodi-send --action="RunScript(/tmp/kodi_probe.py[,video id])"
"""
import base64
import json
import os
import sys
import time
import urllib.error
import urllib.parse
import urllib.request

import xbmcaddon

_addon = xbmcaddon.Addon
xbmcaddon.Addon = lambda addon_id=None: _addon(addon_id or 'plugin.video.youtube')
sys.path.insert(0, xbmcaddon.Addon().getAddonInfo('path'))

from resources.lib.youtube import innertube, sts  # noqa: E402

VIDEO = sys.argv[1] if len(sys.argv) > 1 else 'b7mjp7MDx_w'
OUT = '/tmp/sabr'
SABR_FLAGS = '&rn=1&ump=1&srfvp=1&alr=yes'  # what YouTube's own players add to the SABR address


def varint(n):
    """A protobuf varint."""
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
    """FormatId: 1 itag, 2 last_modified, 3 xtags."""
    body = field_varint(1, fmt['itag'])
    if fmt.get('lastModified'):
        body += field_varint(2, int(fmt['lastModified']))
    if fmt.get('xtags'):
        body += field_bytes(3, fmt['xtags'])
    return body


def abr_request(ustreamer, audio, video, player_time_ms, client):
    """VideoPlaybackAbrRequest asking for audio only: 1 client_abr_state (18/19 viewport, 21 sticky resolution,
    28 player time, 40 enabled track types: 1 audio), 4 player time, 5 ustreamer config, 16/17 preferred audio
    and video formats, 19 streamer_context with 1 client_info (16 client name id, 17 client version)."""
    state = (field_varint(28, player_time_ms) + field_varint(40, 1)
             + field_varint(18, 1920) + field_varint(19, 1080) + field_varint(21, 0))
    client_info = field_varint(16, client['id']) + field_bytes(17, client['context']['clientVersion'])
    return (field_bytes(1, state)
            + field_varint(4, player_time_ms)
            + field_bytes(5, ustreamer)
            + field_bytes(16, format_id(audio))
            + field_bytes(17, format_id(video))
            + field_bytes(19, field_bytes(1, client_info)))


def post(url, body, name, ua):
    """POST one SABR request; keeps the raw reply as <name>.bin and returns how it went."""
    req = urllib.request.Request(url, data=body, method='POST', headers={
        'Content-Type': 'application/x-protobuf', 'Accept-Encoding': 'identity',
        'User-Agent': ua, 'Origin': 'https://www.youtube.com'})
    started = time.time()
    row = {'name': name}
    data = b''
    try:
        with urllib.request.urlopen(req, timeout=60) as resp:
            data = resp.read()
            row['status'] = resp.status
    except urllib.error.HTTPError as exc:
        data = exc.read() or b''
        row['status'] = exc.code
    except Exception as exc:  # noqa: BLE001 (a probe: report whatever went wrong)
        row['error'] = repr(exc)
    row.update(seconds=round(time.time() - started, 2), bytes=len(data))
    with open(os.path.join(OUT, name + '.bin'), 'wb') as handle:
        handle.write(data)
    return row


def ustreamer_config(resp):
    """The answer's videoPlaybackUstreamerConfig as bytes, or None."""
    encoded = (resp.get('playerConfig', {}).get('mediaCommonConfig', {})
               .get('mediaUstreamerRequestConfig', {}).get('videoPlaybackUstreamerConfig'))
    return base64.urlsafe_b64decode(encoded + '=' * (-len(encoded) % 4)) if encoded else None


def summary(key, resp):
    """What an answer offers to play from."""
    data = resp.get('streamingData', {})
    url = data.get('serverAbrStreamingUrl') or ''
    query = urllib.parse.parse_qs(urllib.parse.urlsplit(url).query)
    formats = data.get('adaptiveFormats', [])
    direct = [f['url'] for f in formats if f.get('url')]
    return {'client': key, 'status': resp.get('playabilityStatus', {}).get('status'),
            'sabr_url': bool(url), 'sabr_sparams': query.get('sparams', [''])[0], 'sabr_n': bool(query.get('n')),
            'ustreamer': bool(ustreamer_config(resp)), 'direct': len(direct),
            'direct_n': bool(direct and 'n' in urllib.parse.parse_qs(urllib.parse.urlsplit(direct[0]).query))}


def sabr_try(client, resp):
    """One SABR request for the start of the answer's audio (itag 140 when offered), or None without SABR."""
    data = resp.get('streamingData', {})
    url, ustreamer = data.get('serverAbrStreamingUrl'), ustreamer_config(resp)
    if not (url and ustreamer):
        return None
    formats = data.get('adaptiveFormats', [])
    audio = next((f for f in formats if f.get('itag') == 140), None) or \
        next(f for f in formats if f.get('mimeType', '').startswith('audio/'))
    video = min((f for f in formats if f.get('mimeType', '').startswith('video/mp4')),
                key=lambda f: f.get('bitrate') or 0)
    body = abr_request(ustreamer, audio, video, 0, client)
    return post(url + SABR_FLAGS, body, 'reply_%s' % client['key'], client['ua'])


def player_answer(api, client, signed, timestamp=None):
    """A client's player answer for VIDEO, kept as player_<client>.json."""
    if timestamp:
        body = innertube.tracking_body(VIDEO, timestamp)
    else:
        body = innertube._player_body(VIDEO, innertube.new_cpn(), client)
    resp = api._post('player', body, client, use_auth=signed)
    with open(os.path.join(OUT, 'player_%s.json' % client['key']), 'w') as handle:
        json.dump(resp, handle)
    return resp


def tv_player():
    """(player id, signatureTimestamp, player script address) of the TV player YouTube prescribes now."""
    version = sts.player_id(sts._read(sts.TV_PAGE, innertube.TV_HISTORY['ua']))
    timestamp = sts.tv_signature_timestamp(innertube.TV_HISTORY['ua'])
    return version, timestamp, (sts.TCL_SCRIPT % version) if version and timestamp else None


def main():
    os.makedirs(OUT, exist_ok=True)
    api = innertube.InnerTube()
    version, timestamp, player_url = tv_player()
    out = {'video': VIDEO, 'player_id': version, 'timestamp': timestamp, 'player_url': player_url, 'clients': []}
    runs = [(innertube.TV, True, None), (innertube.TV_HISTORY, True, timestamp)]
    runs += [(client, False, None) for client in innertube.PLAYER_CLIENTS]
    for client, signed, stamp in runs:
        try:
            resp = player_answer(api, client, signed, stamp)
            row = summary(client['key'], resp)
            row['sabr_request'] = sabr_try(client, resp)
        except Exception as exc:  # noqa: BLE001 (a probe: report whatever went wrong)
            row = {'client': client['key'], 'error': repr(exc)[:200]}
        out['clients'].append(row)
    with open(os.path.join(OUT, 'probe.json'), 'w') as handle:
        json.dump(out, handle)


try:
    main()
except Exception as exc:  # noqa: BLE001 (a probe: report whatever went wrong)
    os.makedirs(OUT, exist_ok=True)
    with open(os.path.join(OUT, 'probe.json'), 'w') as handle:
        json.dump({'error': repr(exc)}, handle)
