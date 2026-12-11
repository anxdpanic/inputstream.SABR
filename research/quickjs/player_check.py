# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 inputstream.sabr
"""Checks minted PO tokens against YouTube's player endpoint, with and without them.

Usage: python3 player_check.py <tokens.json> <video_id>
Prints, per client and with/without tokens: playability, SABR address, n parameter, formats.
"""
import json
import os
import re
import sys
import urllib.error
import urllib.request

CLIENTS = {
    'MWEB': {'clientName': 'MWEB', 'clientVersion': os.environ.get('MWEB_VERSION', '2.20261210.01.00'),
             'ua': 'Mozilla/5.0 (iPhone; CPU iPhone OS 18_5 like Mac OS X) AppleWebKit/605.1.15 '
                   '(KHTML, like Gecko) Version/18.5 Mobile/15E148 Safari/604.1', 'id': '2'},
    'WEB_SAFARI': {'clientName': 'WEB', 'clientVersion': '2.20261210.10.00', 'id': '1',
                   'ua': 'Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7) AppleWebKit/605.1.15 '
                         '(KHTML, like Gecko) Version/15.5 Safari/605.1.15,gzip(gfe)'},
    'WEB': {'clientName': 'WEB', 'clientVersion': '2.20261210.10.00',
            'ua': 'Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) '
                  'Chrome/131.0.0.0 Safari/537.36', 'id': '1'},
}


def signature_timestamp(ytcfg_path):
    """The player script's signatureTimestamp, from the script ytcfg names."""
    with open(ytcfg_path) as handle:
        ytcfg = json.load(handle)
    url = 'https://www.youtube.com' + ytcfg['PLAYER_JS_URL']
    with urllib.request.urlopen(url, timeout=30) as reply:
        script = reply.read().decode('utf-8', 'replace')
    match = re.search(r'(?:signatureTimestamp|sts)\s*:\s*(\d{5,8})', script)
    return int(match.group(1)) if match else None


def player(client, video_id, visitor_data, po_token, sts):
    body = {
        'context': {'client': {'clientName': client['clientName'], 'clientVersion': client['clientVersion'],
                               'hl': 'en', 'gl': 'CA', 'visitorData': visitor_data, 'userAgent': client['ua']}},
        'videoId': video_id, 'contentCheckOk': True, 'racyCheckOk': True,
        'playbackContext': {'contentPlaybackContext': {'html5Preference': 'HTML5_PREF_WANTS',
                                                       'signatureTimestamp': sts}},
    }
    if po_token:
        body['serviceIntegrityDimensions'] = {'poToken': po_token}
    request = urllib.request.Request(
        'https://www.youtube.com/youtubei/v1/player?prettyPrint=false', data=json.dumps(body).encode(),
        headers={'Content-Type': 'application/json', 'User-Agent': client['ua'],
                 'X-Goog-Visitor-Id': visitor_data, 'X-Youtube-Client-Name': client['id'],
                 'X-Youtube-Client-Version': client['clientVersion'],
                 'Origin': 'https://www.youtube.com'})
    try:
        with urllib.request.urlopen(request, timeout=30) as reply:
            return json.loads(reply.read())
    except urllib.error.HTTPError as exc:
        return {'error': exc.code}


def summary(response):
    if 'error' in response:
        return 'HTTP %s' % response['error']
    status = response.get('playabilityStatus', {})
    data = response.get('streamingData', {})
    url = data.get('serverAbrStreamingUrl', '')
    formats = data.get('adaptiveFormats', [])
    config = (response.get('playerConfig', {}).get('mediaCommonConfig', {})
              .get('mediaUstreamerRequestConfig', {}).get('videoPlaybackUstreamerConfig'))
    return '%s%s hls=%s sabr=%s n=%s ustreamer=%s formats=%d ciphered=%d direct=%d' % (
        status.get('status'), (' (%s)' % status.get('reason')) if status.get('reason') else '',
        bool(data.get('hlsManifestUrl')),
        bool(url), '&n=' in url, bool(config), len(formats),
        sum(1 for f in formats if 'signatureCipher' in f), sum(1 for f in formats if 'url' in f))


def main():
    with open(sys.argv[1]) as handle:
        minted = json.load(handle)
    video_id = sys.argv[2]
    visitor_data = minted['visitor_data']
    token = minted['tokens'].get(video_id)
    sts = signature_timestamp(os.path.join(os.path.dirname(sys.argv[1]) or '.', 'ytcfg.json'))
    print('signatureTimestamp', sts)
    for name, client in CLIENTS.items():
        for label, po_token in (('with token', token), ('without', None)):
            response = player(client, video_id, visitor_data, po_token, sts)
            print('%-5s %-10s %s' % (name, label, summary(response)))
            if po_token and response.get('streamingData'):
                with open('player-%s.json' % name.lower(), 'w') as out:
                    json.dump(response, out)


if __name__ == '__main__':
    main()
