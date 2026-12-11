# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 inputstream.sabr
"""Play a YouTube video through inputstream.sabr, for testing the add-on on a device.

Runs inside Kodi. It borrows the installed plugin.video.youtube's InnerTube code to ask a client
(an app client signed out, or the TV client signed in) for the video's player response, offers every
H.264 or AV1 video format with AAC audio (MP4), or every VP9 one with Opus (WebM), SDR or HDR, or a
mixed ladder (H.264 up to 480p, VP9 above, with AAC and Opus audio), up to a height, starting with the
smallest so the add-on's quality choice takes over, every audio format of each track with its bitrate (the
default track's best first), and up to ten caption tracks as WebVTT files with setSubtitles,
as a calling add-on would pass them, and plays the response's SABR address with the ListItem
properties inputstream.sabr reads. While the video plays it serves reloads (reload_url) from a local HTTP
server, fetching a fresh player response from the same client; each is logged to /tmp/sabr-reloads.txt.
What it chose is written to /tmp/sabr-play.json.

Usage (on the device):
  kodi-send --action="RunScript(<path>/tools/play.py,<video id>[,<client key>[,avc1|av1|av1hdr|vp9|vp9hdr|vp9aac|mixed[,<max height>[,<max kbit/s>]]]])"
The client key is one of the YouTube add-on's player clients (default android), or tv for its TV client,
signed in with the add-on's sign-in. A max kbit/s caps the bandwidth the quality may use, and starts
playback at the tallest format, so the cap makes the add-on switch down.
"""
import http.server
import json
import os
import sys
import threading
import time
import urllib.parse
import urllib.request

import xbmc
import xbmcaddon
import xbmcgui

_addon = xbmcaddon.Addon
xbmcaddon.Addon = lambda addon_id=None: _addon(addon_id or 'plugin.video.youtube')
sys.path.insert(0, xbmcaddon.Addon().getAddonInfo('path'))

from resources.lib.youtube import innertube  # noqa: E402

OUT = '/tmp/sabr-play.json'
RELOADS = '/tmp/sabr-reloads.txt'
CAPTIONS = '/tmp/sabr-captions'
MAX_CAPTIONS = 10
DEFAULT_MAX_HEIGHT = 1080
# YouTube's ultra-low formats (144p H.264 and VP9, ~30 kbit/s AAC and Opus): listed in adaptiveFormats, but
# a SABR request selecting one is refused (sabr.no_video_selected or sabr.no_audio_selected).
NOT_OVER_SABR = {597, 598, 599, 600}


def client_named(key):
    """The YouTube add-on's player client with this key: one of its playback clients, or its TV client."""
    return next(client for client in innertube.PLAYER_CLIENTS + [innertube.TV] if client['key'] == key)


def player_response(video_id, client, reload_token=None):
    """The client's player response for the video: signed in for the TV client, signed out otherwise.
    A reload passes the server's reload token, when it sent one."""
    body = innertube._player_body(video_id, innertube.new_cpn(), client)
    if reload_token:
        body['playbackContext']['reloadPlaybackContext'] = {'reloadPlaybackParams': {'token': reload_token}}
    return innertube.InnerTube()._post('player', body, client, use_auth=client is innertube.TV)


def ustreamer_config(response):
    """The response's videoPlaybackUstreamerConfig (base64), or None."""
    return (response.get('playerConfig', {}).get('mediaCommonConfig', {})
            .get('mediaUstreamerRequestConfig', {}).get('videoPlaybackUstreamerConfig'))


# The video codecs to ask for: which formats match (by codecs string and height), and the audio mimeTypes.
CODECS = {
    'avc1': (lambda codecs, height: codecs.startswith('avc1'), ('audio/mp4',)),
    'av1': (lambda codecs, height: codecs.startswith('av01') and av1_bit_depth(codecs) == '08',
            ('audio/mp4',)),
    'av1hdr': (lambda codecs, height: codecs.startswith('av01') and av1_bit_depth(codecs) == '10',
               ('audio/mp4',)),
    'vp9': (lambda codecs, height: codecs == 'vp9', ('audio/webm',)),
    'vp9hdr': (lambda codecs, height: codecs == 'vp9.2', ('audio/webm',)),
    # VP9 with AAC: live streams carry no Opus.
    'vp9aac': (lambda codecs, height: codecs == 'vp9', ('audio/mp4',)),
    'mixed': (lambda codecs, height: codecs.startswith('avc1') if height <= 480 else codecs == 'vp9',
              ('audio/mp4', 'audio/webm')),
}


def av1_bit_depth(codecs):
    """The bit depth field of an av01 codecs string (av01.profile.levelTier.bitDepth...)."""
    fields = codecs.split('.')
    return fields[3] if len(fields) > 3 else ''


def codecs_of(fmt):
    """The codecs string of a format's mimeType, e.g. vp9.2 from video/webm; codecs="vp9.2"."""
    return fmt.get('mimeType', '').partition('codecs="')[2].rstrip('"')


def audio_formats(formats, mimes):
    """Every audio format of the mimeTypes (audio/mp4 is AAC, audio/webm is Opus), the default track
    first, each track's highest bitrate first."""
    audios = [f for f in formats if f.get('mimeType', '').startswith(mimes) and f['itag'] not in NOT_OVER_SABR]
    return sorted(audios, key=lambda f: (not f.get('audioTrack', {}).get('audioIsDefault', True),
                                         f.get('audioTrack', {}).get('id', ''), -f.get('bitrate', 0)))


def track_entry(fmt):
    """itag:lastModified[:xtags]|trackId|language|flags|name|bitrate, as inputstream.sabr reads an audio
    format."""
    track = fmt.get('audioTrack', {})
    name = track.get('displayName', '')
    flags = ''.join(flag for flag, on in (('d', track.get('audioIsDefault')),
                                           ('o', 'original' in name),
                                           ('u', 'dubbed' in name)) if on)
    track_id = track.get('id', '')
    return '|'.join((format_id(fmt), track_id, track_id.split('.')[0], flags,
                     urllib.parse.quote(name, safe=''), str(fmt.get('bitrate', 0))))


def video_candidates(formats, matches, max_height):
    """The videos whose codecs string matches, up to max_height, lowest bitrate first."""
    videos = [f for f in formats if f.get('mimeType', '').startswith('video/')
              and matches(codecs_of(f), f.get('height', 0)) and f.get('height', 0) <= max_height
              and f['itag'] not in NOT_OVER_SABR]
    return sorted(videos, key=lambda f: f.get('bitrate', 0))


def format_id(fmt):
    """itag:lastModified[:xtags], as inputstream.sabr reads a format."""
    text = '%d:%s' % (fmt['itag'], fmt.get('lastModified', '0'))
    return text + (':' + fmt['xtags'] if fmt.get('xtags') else '')


def candidate(fmt):
    """itag:lastModified[:xtags]|bitrate|width|height, as inputstream.sabr reads a video candidate."""
    return '%s|%d|%d|%d' % (format_id(fmt), fmt.get('bitrate', 0), fmt.get('width', 0),
                            fmt.get('height', 0))


def caption_tracks(response):
    """The response's caption tracks: languageCode, name and baseUrl each."""
    return (response.get('captions', {}).get('playerCaptionsTracklistRenderer', {})
            .get('captionTracks', []))


def vtt_address(base_url):
    """A caption track's address asking for WebVTT, replacing the format it names (often srv3)."""
    parts = urllib.parse.urlsplit(base_url)
    query = [(key, value) for key, value in urllib.parse.parse_qsl(parts.query) if key != 'fmt']
    return urllib.parse.urlunsplit(parts._replace(query=urllib.parse.urlencode(query + [('fmt', 'vtt')])))


def caption_file(video_id, track, client):
    """Fetches a caption track as WebVTT into a file named <video>.<language>.vtt, as Kodi reads the
    language of an external subtitle from its file name; None when it can't be fetched."""
    os.makedirs(CAPTIONS, exist_ok=True)
    language = track.get('languageCode', 'und') + ('-auto' if track.get('kind') == 'asr' else '')
    target = os.path.join(CAPTIONS, '%s.%s.vtt' % (video_id, language))
    request = urllib.request.Request(vtt_address(track['baseUrl']), headers={'User-Agent': client['ua']})
    try:
        with urllib.request.urlopen(request, timeout=20) as reply, open(target, 'wb') as handle:
            handle.write(reply.read())
    except OSError:
        return None
    return target


def list_item(url, config, audios, videos, client, max_kbps, reload_url):
    """A ListItem that plays the SABR address through inputstream.sabr."""
    item = xbmcgui.ListItem(path=url)
    item.setContentLookup(False)
    item.setProperty('inputstream', 'inputstream.sabr')
    properties = {
        'ustreamer_config': config,
        'audio_format': format_id(audios[0]),
        'video_format': format_id(videos[-1] if max_kbps else videos[0]),
        'video_formats': ','.join(candidate(video) for video in videos),
        'client_name': str(client['id']),
        'client_version': client['context']['clientVersion'],
        'user_agent': client['ua'],
        'reload_url': reload_url,
    }
    if max_kbps:
        properties['max_bandwidth'] = str(max_kbps * 1000)
    if len(audios) > 1:
        properties['audio_tracks'] = ','.join(track_entry(audio) for audio in audios)
    for name, value in properties.items():
        item.setProperty('inputstream.sabr.' + name, value)
    return item


def reload_reply(video_id, client, query):
    """The form-encoded reload reply from a fresh player response, or None when it has no SABR address."""
    token = query.get('token', [None])[0]
    response = player_response(video_id, client, token)
    url = response.get('streamingData', {}).get('serverAbrStreamingUrl')
    config = ustreamer_config(response)
    with open(RELOADS, 'a') as handle:
        handle.write('%s reason=%s token=%s fresh=%s\n' % (time.strftime('%H:%M:%S'), query.get('reason', ['?'])[0],
                                                          bool(token), bool(url and config)))
    if not (url and config):
        return None
    return urllib.parse.urlencode({'url': url, 'ustreamer_config': config})


def reload_server(video_id, client):
    """A local HTTP server answering the add-on's reloads, running on its own thread."""
    class Handler(http.server.BaseHTTPRequestHandler):
        def do_GET(self):
            parsed = urllib.parse.urlparse(self.path)
            reply = reload_reply(video_id, client, urllib.parse.parse_qs(parsed.query)) \
                if parsed.path == '/reload' else None
            if reply is None:
                self.send_error(404 if parsed.path != '/reload' else 502)
                return
            body = reply.encode()
            self.send_response(200)
            self.send_header('Content-Type', 'application/x-www-form-urlencoded')
            self.send_header('Content-Length', str(len(body)))
            self.end_headers()
            self.wfile.write(body)

        def log_message(self, *args):
            pass

    server = http.server.ThreadingHTTPServer(('127.0.0.1', 0), Handler)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    return server


def wait_while_playing(player, monitor):
    """Waits for playback to start (up to 30 s), then for it to end."""
    for _ in range(30):
        if player.isPlaying() or monitor.waitForAbort(1):
            break
    while player.isPlaying() and not monitor.waitForAbort(1):
        pass


def write_summary(summary):
    with open(OUT, 'w') as handle:
        json.dump(summary, handle, indent=1)


def main(args):
    video_id = args[0] if args else 'b7mjp7MDx_w'
    client = client_named(args[1] if len(args) > 1 else 'android')
    matches, audio_mimes = CODECS[args[2] if len(args) > 2 else 'avc1']
    response = player_response(video_id, client)
    data = response.get('streamingData', {})
    formats = data.get('adaptiveFormats', [])
    url, config = data.get('serverAbrStreamingUrl'), ustreamer_config(response)
    max_height = int(args[3]) if len(args) > 3 else DEFAULT_MAX_HEIGHT
    max_kbps = int(args[4]) if len(args) > 4 else 0
    audios, videos = audio_formats(formats, audio_mimes), video_candidates(formats, matches, max_height)
    summary = {'video': video_id, 'client': client['key'],
               'status': response.get('playabilityStatus', {}).get('status'),
               'sabr_url': bool(url), 'ustreamer_config': bool(config),
               'audio_formats': ['%s %s %dk' % (a['itag'], a.get('audioTrack', {}).get('displayName', ''),
                                                a.get('bitrate', 0) // 1000) for a in audios],
               'video_formats': ['%s %sp %s' % (v['itag'], v.get('height'), codecs_of(v)) for v in videos],
               'reason': response.get('playabilityStatus', {}).get('reason'),
               'sabr_has_n': bool(url) and '&n=' in url}
    write_summary(summary)
    captions = [caption_file(video_id, track, client) for track in caption_tracks(response)[:MAX_CAPTIONS]]
    summary['captions'] = [path for path in captions if path]
    write_summary(summary)
    if url and config and audios and videos:
        server = reload_server(video_id, client)
        reload_url = 'http://127.0.0.1:%d/reload' % server.server_address[1]
        item = list_item(url, config, audios, videos, client, max_kbps, reload_url)
        item.setSubtitles(summary['captions'])
        player = xbmc.Player()
        player.play(url, item)
        wait_while_playing(player, xbmc.Monitor())
        server.shutdown()


main(sys.argv[1:])
