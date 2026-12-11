# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 inputstream.sabr
"""Plays a saved MWEB player response through inputstream.sabr, with or without a PO token,
and records the playback position every 5 s.

Usage (on the device):
  kodi-send --action="RunScript(/home/osmc/qjs-try/pot/play_pot.py,token|none,<seconds>)"
Reads player-mweb.json and tokens.json beside it; writes /tmp/pot-play.txt.
"""
import json
import os
import sys
import time

import xbmc
import xbmcgui

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = '/tmp/pot-play.txt'
CLIENT_VERSION = '2.20261210.01.00'
UA = ('Mozilla/5.0 (iPhone; CPU iPhone OS 18_5 like Mac OS X) AppleWebKit/605.1.15 '
      '(KHTML, like Gecko) Version/18.5 Mobile/15E148 Safari/604.1')


def load(name):
    with open(os.path.join(HERE, name)) as handle:
        return json.load(handle)


def format_id(fmt):
    text = '%d:%s' % (fmt['itag'], fmt.get('lastModified', '0'))
    return text + (':' + fmt['xtags'] if fmt.get('xtags') else '')


def candidate(fmt):
    return '%s|%d|%d|%d' % (format_id(fmt), fmt.get('bitrate', 0), fmt.get('width', 0), fmt.get('height', 0))


def list_item(response, po_token):
    data = response['streamingData']
    formats = data['adaptiveFormats']
    videos = sorted((f for f in formats if f['mimeType'].startswith('video/mp4; codecs="avc1')
                     and f.get('height', 0) <= 720), key=lambda f: f.get('bitrate', 0))
    audios = sorted((f for f in formats if f['mimeType'].startswith('audio/mp4')
                     and f['itag'] not in (599, 600)), key=lambda f: -f.get('bitrate', 0))
    config = response['playerConfig']['mediaCommonConfig']['mediaUstreamerRequestConfig'][
        'videoPlaybackUstreamerConfig']
    url = data['serverAbrStreamingUrl']
    solved = os.path.join(HERE, 'sabr-solved.txt')
    if os.path.exists(solved):
        with open(solved) as handle:
            url = handle.read().strip()
    item = xbmcgui.ListItem(path=url)
    item.setContentLookup(False)
    item.setProperty('inputstream', 'inputstream.sabr')
    properties = {
        'ustreamer_config': config, 'audio_format': format_id(audios[0]),
        'video_format': format_id(videos[0]), 'video_formats': ','.join(candidate(v) for v in videos),
        'client_name': '2', 'client_version': CLIENT_VERSION, 'user_agent': UA,
    }
    if po_token:
        properties['po_token'] = po_token
    for name, value in properties.items():
        item.setProperty('inputstream.sabr.' + name, value)
    return url, item


def main(args):
    mode = args[0] if args else 'token'
    seconds = int(args[1]) if len(args) > 1 else 60
    minted = load('tokens.json')
    po_token = minted['tokens'][minted['visitor_data']] if mode == 'token' else None
    url, item = list_item(load('player-mweb.json'), po_token)
    player, monitor = xbmc.Player(), xbmc.Monitor()
    lines = ['mode=%s' % mode]
    player.play(url, item)
    started = time.time()
    while time.time() - started < seconds and not monitor.waitForAbort(5):
        position = player.getTime() if player.isPlaying() else -1
        lines.append('%3ds playing=%s position=%.1f' % (time.time() - started, player.isPlaying(), position))
        with open(OUT, 'w') as handle:
            handle.write('\n'.join(lines) + '\n')
    if player.isPlaying():
        player.stop()
    lines.append('done')
    with open(OUT, 'w') as handle:
        handle.write('\n'.join(lines) + '\n')


main(sys.argv[1:])
