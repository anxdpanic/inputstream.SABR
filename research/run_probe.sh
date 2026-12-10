#!/bin/sh
# Run kodi_probe.py inside Kodi on a device and copy its results here.
#   VERO      ssh target of the device (user@host), required
#   VERO_KEY  ssh key for it (default ~/.ssh/id_rsa)
#   argv      output folder (default ./sabr-out), optional video id
# Prints each client's summary; the raw answers and SABR replies are left in the output folder.
set -e
: "${VERO:?set VERO to the device's ssh target, e.g. osmc@<address>}"
KEY="${VERO_KEY:-$HOME/.ssh/id_rsa}"
HERE=$(dirname "$0")
OUT="${1:-./sabr-out}"
scp -q -i "$KEY" "$HERE/kodi_probe.py" "$VERO:/tmp/"
ssh -i "$KEY" "$VERO" "rm -rf /tmp/sabr; kodi-send --action='RunScript(/tmp/kodi_probe.py${2:+,$2})' >/dev/null; for i in \$(seq 120); do [ -s /tmp/sabr/probe.json ] && break; sleep 1; done"
rm -rf "$OUT"; mkdir -p "$OUT"
scp -q -i "$KEY" "$VERO:/tmp/sabr/*" "$OUT/"
python -I -c "
import json, sys
d = json.load(open(sys.argv[1]))
print({k: d.get(k) for k in ('video', 'player_id', 'timestamp', 'error')})
for c in d.get('clients', []):
    print(c)
" "$OUT/probe.json"
