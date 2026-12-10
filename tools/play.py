# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 inputstream.sabr
"""Play a YouTube video through inputstream.sabr, for testing the add-on on a device.

Runs inside Kodi. It borrows the installed plugin.video.youtube's InnerTube code to ask a client
(an app client signed out, or the TV client signed in) for the video's player response, offers every
H.264 or AV1 video format with AAC audio (MP4), or every VP9 one with Opus (WebM), SDR or HDR, up to a
height, starting with the smallest so the add-on's quality choice takes over, and plays the response's
SABR address with the ListItem properties inputstream.sabr reads.
What it chose is written to /tmp/sabr-play.json.

Usage (on the device):
  kodi-send --action="RunScript(<path>/tools/play.py,<video id>[,<client key>[,avc1|av1|av1hdr|vp9|vp9hdr[,<max height>]]])"
The client key is one of the YouTube add-on's player clients (default android), or tv for its TV client,
signed in with the add-on's sign-in.
"""
import json
import sys

import xbmc
import xbmcaddon
import xbmcgui

_addon = xbmcaddon.Addon
xbmcaddon.Addon = lambda addon_id=None: _addon(addon_id or 'plugin.video.youtube')
sys.path.insert(0, xbmcaddon.Addon().getAddonInfo('path'))

from resources.lib.youtube import innertube  # noqa: E402

OUT = '/tmp/sabr-play.json'
DEFAULT_MAX_HEIGHT = 1080


def client_named(key):
    """The YouTube add-on's player client with this key: one of its playback clients, or its TV client."""
    return next(client for client in innertube.PLAYER_CLIENTS + [innertube.TV] if client['key'] == key)


def player_response(video_id, client):
    """The client's player response for the video: signed in for the TV client, signed out otherwise."""
    body = innertube._player_body(video_id, innertube.new_cpn(), client)
    return innertube.InnerTube()._post('player', body, client, use_auth=client is innertube.TV)


def ustreamer_config(response):
    """The response's videoPlaybackUstreamerConfig (base64), or None."""
    return (response.get('playerConfig', {}).get('mediaCommonConfig', {})
            .get('mediaUstreamerRequestConfig', {}).get('videoPlaybackUstreamerConfig'))


# The video codecs to ask for: which of a format's codecs strings match, and the audio mimeType to pair.
CODECS = {
    'avc1': (lambda codecs: codecs.startswith('avc1'), 'audio/mp4'),
    'av1': (lambda codecs: codecs.startswith('av01') and av1_bit_depth(codecs) == '08', 'audio/mp4'),
    'av1hdr': (lambda codecs: codecs.startswith('av01') and av1_bit_depth(codecs) == '10', 'audio/mp4'),
    'vp9': (lambda codecs: codecs == 'vp9', 'audio/webm'),
    'vp9hdr': (lambda codecs: codecs == 'vp9.2', 'audio/webm'),
}


def av1_bit_depth(codecs):
    """The bit depth field of an av01 codecs string (av01.profile.levelTier.bitDepth...)."""
    fields = codecs.split('.')
    return fields[3] if len(fields) > 3 else ''


def codecs_of(fmt):
    """The codecs string of a format's mimeType, e.g. vp9.2 from video/webm; codecs="vp9.2"."""
    return fmt.get('mimeType', '').partition('codecs="')[2].rstrip('"')


def pick_audio(formats, mime):
    """The highest-bitrate audio of a mimeType (audio/mp4 is AAC, audio/webm is Opus)."""
    audio = [f for f in formats if f.get('mimeType', '').startswith(mime)]
    return max(audio, key=lambda f: f.get('bitrate', 0), default=None)


def video_candidates(formats, matches, max_height):
    """The videos whose codecs string matches, up to max_height, lowest bitrate first."""
    videos = [f for f in formats if f.get('mimeType', '').startswith('video/')
              and matches(codecs_of(f)) and f.get('height', 0) <= max_height]
    return sorted(videos, key=lambda f: f.get('bitrate', 0))


def format_id(fmt):
    """itag:lastModified[:xtags], as inputstream.sabr reads a format."""
    text = '%d:%s' % (fmt['itag'], fmt.get('lastModified', '0'))
    return text + (':' + fmt['xtags'] if fmt.get('xtags') else '')


def candidate(fmt):
    """itag:lastModified[:xtags]|bitrate|width|height, as inputstream.sabr reads a video candidate."""
    return '%s|%d|%d|%d' % (format_id(fmt), fmt.get('bitrate', 0), fmt.get('width', 0),
                            fmt.get('height', 0))


def list_item(url, config, audio, videos, client):
    """A ListItem that plays the SABR address through inputstream.sabr."""
    item = xbmcgui.ListItem(path=url)
    item.setContentLookup(False)
    item.setProperty('inputstream', 'inputstream.sabr')
    properties = {
        'ustreamer_config': config,
        'audio_format': format_id(audio),
        'video_format': format_id(videos[0]),
        'video_formats': ','.join(candidate(video) for video in videos),
        'client_name': str(client['id']),
        'client_version': client['context']['clientVersion'],
        'user_agent': client['ua'],
    }
    for name, value in properties.items():
        item.setProperty('inputstream.sabr.' + name, value)
    return item


def write_summary(summary):
    with open(OUT, 'w') as handle:
        json.dump(summary, handle, indent=1)


def main(args):
    video_id = args[0] if args else 'b7mjp7MDx_w'
    client = client_named(args[1] if len(args) > 1 else 'android')
    matches, audio_mime = CODECS[args[2] if len(args) > 2 else 'avc1']
    response = player_response(video_id, client)
    data = response.get('streamingData', {})
    formats = data.get('adaptiveFormats', [])
    url, config = data.get('serverAbrStreamingUrl'), ustreamer_config(response)
    max_height = int(args[3]) if len(args) > 3 else DEFAULT_MAX_HEIGHT
    audio, videos = pick_audio(formats, audio_mime), video_candidates(formats, matches, max_height)
    summary = {'video': video_id, 'client': client['key'],
               'status': response.get('playabilityStatus', {}).get('status'),
               'sabr_url': bool(url), 'ustreamer_config': bool(config),
               'audio': audio and format_id(audio), 'audio_mime': audio and audio.get('mimeType'),
               'video_formats': ['%s %sp %s' % (v['itag'], v.get('height'), codecs_of(v)) for v in videos],
               'reason': response.get('playabilityStatus', {}).get('reason'),
               'sabr_has_n': bool(url) and '&n=' in url}
    write_summary(summary)
    if url and config and audio and videos:
        xbmc.Player().play(url, list_item(url, config, audio, videos, client))


main(sys.argv[1:])
