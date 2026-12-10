#!/bin/sh
# Ask for 1 MB of each address in a 'label address' file, from the device (its addresses are bound to its IP).
#   VERO, VERO_KEY  as for run_probe.sh
#   argv            the file solve_n.py wrote
set -e
: "${VERO:?set VERO to the device's ssh target, e.g. osmc@<address>}"
KEY="${VERO_KEY:-$HOME/.ssh/id_rsa}"
tr -d '\r' < "$1" | ssh -i "$KEY" "$VERO" 'while read label url; do printf "%s " "$label"; curl -s -o /dev/null -w "%{http_code} %{size_download} bytes\n" -A "Mozilla/5.0" "$url&range=0-999999"; done'
