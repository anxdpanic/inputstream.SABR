# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 inputstream.sabr
"""Prototype driver: fetch a BotGuard challenge, run it in QuickJS, get an
integrity token, and print PO tokens. Python does only the HTTP; QuickJS runs
the challenge.

Usage: python3 driver.py <qjs> <bg.mjs> <workdir> [video_id ...]
Writes <workdir>/tokens.json with visitor_data and tokens per binding.
"""
import json
import re
import subprocess
import sys
import time
import urllib.request

UA = ('Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 '
      '(KHTML, like Gecko) Chrome/131.0.0.0 Safari/537.36')
REQUEST_KEY = 'O43z0dpjhgX20SCx4KAo'
GOOG_API_KEY = 'AIzaSyDyT5W0Jh49F30Pqqtyfdf7pDLFKLJoAnw'
GENERATE_IT = 'https://jnn-pa.googleapis.com/$rpc/google.internal.waa.v1.Waa/GenerateIT'


def fetch(url, data=None, headers=None):
    request = urllib.request.Request(url, data=data, headers=headers or {})
    with urllib.request.urlopen(request, timeout=30) as response:
        return response.read().decode('utf-8')


def fetch_homepage():
    return fetch('https://www.youtube.com', headers={
        'user-agent': UA, 'accept': '*/*', 'accept-language': 'en-US,en;q=0.7'})


def extract_ytcfg(page):
    match = re.search(r'ytcfg\.set\(({.+?})\);', page, re.S)
    if not match:
        raise RuntimeError('no ytcfg in homepage')
    return json.loads(match.group(1))


def extract_att(page):
    match = re.search(r'window\.ytAtN\(\s*({[\s\S]*?})\s*\)', page)
    if not match:
        raise RuntimeError('no ytAtN challenge in homepage')
    return match.group(1)


def interpreter_url(att):
    decoded = att.encode().decode('unicode_escape').replace(r'\/', '/')
    match = re.search(
        r'privateDoNotAccessOrElseTrustedResourceUrlWrappedValue["\']?\s*:\s*["\']([^"\']+)', decoded)
    if not match:
        raise RuntimeError('no interpreter url in challenge')
    url = match.group(1)
    return 'https:' + url if url.startswith('//') else url


def generate_it(snapshot):
    body = json.dumps([REQUEST_KEY, snapshot]).encode()
    return fetch(GENERATE_IT, data=body, headers={
        'content-type': 'application/json+protobuf', 'x-goog-api-key': GOOG_API_KEY,
        'x-user-agent': 'grpc-web-javascript/0.1', 'user-agent': UA})


def write(path, text):
    with open(path, 'w', encoding='utf-8') as out:
        out.write(text)


def run_challenge(qjs, script, workdir, bindings):
    process = subprocess.Popen(
        [qjs, script, workdir + '/ytcfg.json', workdir + '/att.txt',
         workdir + '/interpreter.js'] + bindings,
        stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    tokens = {}
    for line in process.stdout:
        kind, _, rest = line.rstrip('\n').partition(' ')
        if kind == 'SNAPSHOT':
            started = time.time()
            reply = generate_it(rest)
            integrity = json.loads(reply)[0]
            tokens['__it_length'] = len(integrity) if integrity else 0
            print('GenerateIT in %.0f ms: %s' % ((time.time() - started) * 1000, reply[:80]),
                  file=sys.stderr)
            process.stdin.write(json.dumps(json.loads(reply)) + '\n')
            process.stdin.flush()
        elif kind == 'TOKEN':
            binding, _, token = rest.partition(' ')
            tokens[binding] = token
    if process.wait() != 0:
        raise RuntimeError('qjs failed')
    return tokens


def main():
    qjs, script, workdir = sys.argv[1:4]
    video_ids = sys.argv[4:]
    started = time.time()
    page = fetch_homepage()
    ytcfg = extract_ytcfg(page)
    att = extract_att(page)
    visitor_data = ytcfg['INNERTUBE_CONTEXT']['client']['visitorData']
    write(workdir + '/ytcfg.json', json.dumps(ytcfg))
    write(workdir + '/att.txt', att)
    write(workdir + '/interpreter.js', fetch(interpreter_url(att), headers={'user-agent': UA}))
    tokens = run_challenge(qjs, script, workdir, [visitor_data] + video_ids)
    it_length = tokens.pop('__it_length', None)
    write(workdir + '/tokens.json', json.dumps({'visitor_data': visitor_data, 'tokens': tokens, 'it_length': it_length}))
    print('done in %.1f s, %d tokens' % (time.time() - started, len(tokens)), file=sys.stderr)


if __name__ == '__main__':
    main()
