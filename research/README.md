# SABR and signed-in playback: research notes

Research for members-only playback (anxdpanic/plugin.video.youtube#1668), 2026-12-10, on a Vero V (Kodi 21.3) signed in with the TV sign-in.
Nothing here is part of the add-on: these scripts probe YouTube from a device and record what was found.

## Findings

**Why members-only videos don't play.** The add-on plays from visionos, iOS and Android, which give direct
stream addresses. Those clients refuse the TV sign-in ("Request contains an invalid argument"), so they always
ask as a signed-out viewer, and YouTube gives a signed-out viewer the "Join this channel" refusal. The
identities that take the sign-in are the TV ones:

| Client (signed in) | Player answer | Streams |
|---|---|---|
| tv (TVHTML5, current) | OK, logged in | SABR only (`serverAbrStreamingUrl`), address carries `n` |
| tv_history (Samsung Tizen identity, with the player's signatureTimestamp) | OK | 36 direct addresses, each carrying `n` |
| TVHTML5_SIMPLY | "invalid argument" | none |
| TVHTML5_SIMPLY_EMBEDDED_PLAYER | ERROR | none |

**SABR works from the add-on.** A hand-encoded `VideoPlaybackAbrRequest` (protobuf, see `kodi_probe.py`) sent to
the app clients' `serverAbrStreamingUrl` returns HTTP 200 with a UMP stream (see `ump.py`): the format's
initialization metadata, the 4.4 KB init segment (index included), the first ~10 s media segment, the
next-request policy, and stream protection status 1 (no PO token asked for). So a service-side SABR session
feeding ISA through a generated DASH manifest is workable, if the app clients ever stop giving direct addresses.

**The TV addresses refuse it.** The same SABR request to the TV client's address gets HTTP 403 with an empty
body, with `n` as given or removed. Its address differs from the app clients' by carrying `n`.

**`n` is not the only gate.** With yt-dlp's solver (yt-dlp-ejs on deno, used on a PC for diagnosis only) the
tv_history address's `n` was solved against the matching player (98ec7f09, tcl variant, with its
signatureTimestamp 20793001 in the request). Fetched from the device, 1 MB of itag 140:

| Address | Result |
|---|---|
| Android, signed out (control) | 200, 1,000,000 bytes |
| tv_history, signed in, `n` as given | 403 |
| tv_history, signed in, `n` solved | 403 |

So signed-in TV streams need something more than `n`; a PO token (BotGuard attestation) is the likely candidate,
not yet proven.

**Running the player's JavaScript in pure Python.** The TV player (tv-player-ias.js, 2.6 MB) is ES5: 5
`let`/`const`, 1 spread, no arrow functions or classes. esprima-python parses it in 10.5 s on a desktop PC
(958,118 nodes). The `n` transform could not be found in it: none of the known text patterns match, the 7
calls passing "n" are logger tags and query reads, and the only n-shaped function is a wasm-to-JS memory module.

**Constraints.** No JavaScript runtime on the device and no external solver service. With those, and `n`
alone not being enough, members-only playback isn't reachable; the add-on says so plainly instead (anxdpanic/plugin.video.youtube#1682).

**A JavaScript runtime on the device.** `quickjs/` tries an embedded QuickJS (2026-12-11): it solves `n` with
yt-dlp's solver and mints PO tokens, and signed-out MWEB SABR streams play through inputstream.sabr once `n`
is solved. See [quickjs/README.md](quickjs/README.md).

## Scripts

| Script | Runs on | Does |
|---|---|---|
| `kodi_probe.py` | the device, inside Kodi | each client's player answer, and one SABR request where offered |
| `run_probe.sh` | the PC | copies `kodi_probe.py` over, runs it, brings the results back |
| `ump.py` | the PC | decodes a saved SABR reply |
| `solve_n.py` | the PC (needs yt-dlp, yt-dlp-ejs, deno) | solves tv_history's `n`, writes the addresses to fetch |
| `fetch_on_device.sh` | the PC | fetches 1 MB of each of those addresses from the device |
| `player_n_search.py` | the PC (needs esprima-python) | parses a TV player and looks for the `n` transform |

The device scripts need `VERO` set to its ssh target (and `VERO_KEY` when the key isn't `~/.ssh/id_rsa`), and
the add-on installed at a version with `sts.py` (8.0.0~beta12 or later).

```sh
VERO=osmc@<device> sh research/run_probe.sh sabr-out
python research/ump.py sabr-out/reply_android.bin
python research/solve_n.py <yt-dlp dir> sabr-out > urls.txt
VERO=osmc@<device> sh research/fetch_on_device.sh urls.txt
python research/player_n_search.py <esprima source dir> tv-player-ias.js
```

Saved player answers hold stream addresses bound to the device's IP address; keep them out of the repository.
