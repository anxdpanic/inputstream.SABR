#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 inputstream.sabr
"""Updates the add-on's copy of yt-dlp-ejs, the solver for YouTube's `n` challenge (see src/sabr/NSolver).

Downloads the given version's wheel from PyPI, checks it against the SHA-256 PyPI lists for it, and writes
its two solver scripts (core.min.js, lib.min.js) and the version to inputstream.sabr/resources/ejs/. The
scripts carry their licences in their headers: yt-dlp-ejs is Unlicense, its bundled astring MIT and meriyah ISC.

Usage: python tools/update-ejs.py <version, e.g. 0.9.0>
"""
import hashlib
import io
import json
import os
import sys
import urllib.request
import zipfile

TARGET = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'inputstream.sabr', 'resources', 'ejs')
SCRIPTS = ('core.min.js', 'lib.min.js')


def wheel_entry(version):
    """PyPI's entry for the version's universal wheel: its address and SHA-256."""
    with urllib.request.urlopen('https://pypi.org/pypi/yt-dlp-ejs/%s/json' % version, timeout=30) as reply:
        release = json.load(reply)
    return next(entry for entry in release['urls'] if entry['filename'].endswith('-py3-none-any.whl'))


def download(entry):
    """The wheel's bytes, checked against PyPI's SHA-256."""
    with urllib.request.urlopen(entry['url'], timeout=60) as reply:
        data = reply.read()
    if hashlib.sha256(data).hexdigest() != entry['digests']['sha256']:
        raise SystemExit('the wheel does not match its SHA-256')
    return data


def write_scripts(wheel, version):
    os.makedirs(TARGET, exist_ok=True)
    with zipfile.ZipFile(io.BytesIO(wheel)) as archive:
        for name in SCRIPTS:
            with open(os.path.join(TARGET, name), 'wb') as out:
                out.write(archive.read('yt_dlp_ejs/yt/solver/' + name))
    with open(os.path.join(TARGET, 'VERSION'), 'w') as out:
        out.write(version + '\n')


def main():
    if len(sys.argv) != 2:
        raise SystemExit(__doc__)
    version = sys.argv[1]
    write_scripts(download(wheel_entry(version)), version)
    print('yt-dlp-ejs %s written to %s' % (version, os.path.normpath(TARGET)))


if __name__ == '__main__':
    main()
