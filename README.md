# inputstream.SABR

SABR (server ABR) playback for Kodi, kept apart from the YouTube add-on
([anxdpanic/plugin.video.youtube](https://github.com/anxdpanic/plugin.video.youtube)).

YouTube gives some clients, including the signed-in TV client, only a `serverAbrStreamingUrl` and no direct
stream addresses. Kodi can't play those today. This repository is for making it play them.

## Layout

| Folder | Holds |
|---|---|
| `inputstream.sabr/` | the add-on's `addon.xml` template and resources |
| `src/kodi/` | the Kodi InputStream instance and the add-on's entry point |
| `tools/` | `vero-build.sh`: build, test and install on a Vero over ssh |
| `docs/` | [BUILDING.md](docs/BUILDING.md): how to build, on a device and in Kodi's add-on build |
| `research/` | findings so far and the scripts that probe YouTube from a device; see its README |
