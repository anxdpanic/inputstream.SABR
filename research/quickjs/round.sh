#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 inputstream.sabr
# One round: mint with QuickJS, fetch an MWEB player response for that visitor, probe SABR.
# Usage (on the Vero, in ~/qjs-try/pot): sh round.sh <video id>
VIDEO=${1:-dQw4w9WgXcQ}
rm -f tokens.json player-mweb.json
timeout 120 python3 -W ignore driver.py ~/qjs-try/quickjs/build/qjs ./bg.mjs . "$VIDEO" >/dev/null 2>&1
if [ ! -f tokens.json ]; then echo "no integrity token"; exit 0; fi
python3 player_check.py tokens.json "$VIDEO" | grep "MWEB  with"
python3 sabr_probe.py player-mweb.json tokens.json
