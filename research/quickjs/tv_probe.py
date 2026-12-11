# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 inputstream.sabr
"""Signed-in TV player response for a video, with the tcl TV player's 8-digit signatureTimestamp, saved
for n solving and SABR probes. Runs inside Kodi, borrowing the installed YouTube add-on's sign-in.

Usage (on the device):
  kodi-send --action="RunScript(/home/osmc/qjs-try/pot/tv_probe.py,<video id>)"
Writes player-tv.json and tv-player-url.txt beside it, and a summary to /tmp/tv-probe.txt.
"""
import json
import os
import re
import sys
import urllib.request

import xbmcaddon

_addon = xbmcaddon.Addon
xbmcaddon.Addon = lambda addon_id=None: _addon(addon_id or 'plugin.video.youtube')
sys.path.insert(0, xbmcaddon.Addon().getAddonInfo('path'))

from resources.lib.youtube import innertube  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
TCL_SCRIPT = 'https://www.youtube.com/s/player/%s/tv-player-ias-tcl.vflset/tv-player-ias-tcl.js'


def read(url, ua):
    request = urllib.request.Request(url, headers={'User-Agent': ua})
    with urllib.request.urlopen(request, timeout=30) as reply:
        return reply.read().decode('utf-8', 'replace')


def tv_player(ua):
    """(script address, 8-digit signatureTimestamp) of the player the TV page loads."""
    version = re.search(r'/s/player/([\w-]+)/', read('https://www.youtube.com/tv', ua)).group(1)
    url = TCL_SCRIPT % version
    timestamp = int(re.search(r'(?:signatureTimestamp|sts)\s*:\s*(\d{5,8})\b', read(url, ua)).group(1))
    return url, timestamp


def main(args):
    video_id = args[0] if args else 'dQw4w9WgXcQ'
    client = innertube.TV
    url, timestamp = tv_player(client['ua'])
    body = innertube._player_body(video_id, innertube.new_cpn(), client)
    body['playbackContext']['contentPlaybackContext']['signatureTimestamp'] = timestamp
    resp = innertube.InnerTube()._post('player', body, client, use_auth=True)
    with open(os.path.join(HERE, 'player-tv.json'), 'w') as handle:
        json.dump(resp, handle)
    with open(os.path.join(HERE, 'tv-player-url.txt'), 'w') as handle:
        handle.write(url)
    status = resp.get('playabilityStatus', {})
    data = resp.get('streamingData', {})
    sabr = data.get('serverAbrStreamingUrl', '')
    with open('/tmp/tv-probe.txt', 'w') as handle:
        handle.write('video %s player %s sts %d signed_in %s\nstatus %s %s\nsabr %s n %s formats %d\n' % (
            video_id, url.split('/')[5], timestamp, innertube.InnerTube.signed_in(), status.get('status'),
            status.get('reason') or '', bool(sabr), '&n=' in sabr, len(data.get('adaptiveFormats', []))))


main(sys.argv[1:])
