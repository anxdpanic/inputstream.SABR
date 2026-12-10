# inputstream.sabr

A Kodi InputStream add-on that plays YouTube's SABR (server ABR) streams, kept apart from the YouTube add-on
([anxdpanic/plugin.video.youtube](https://github.com/anxdpanic/plugin.video.youtube)).

YouTube gives some clients, including the signed-in TV client, only a `serverAbrStreamingUrl` and no direct
stream addresses. Kodi can't play those on its own. inputstream.sabr speaks the SABR protocol, demuxes the
fragmented MP4 or WebM it carries, and hands Kodi ready audio and video packets.

**Status:** plays public videos from the app clients' SABR addresses on Kodi 21: H.264, AV1 and VP9 video
(up to 2160p60, SDR or HDR10) with AAC or Opus audio, with seeking and pausing. See [the limits](docs/DESIGN.md#limits-of-this-version).

## Installing

Build it as [docs/BUILDING.md](docs/BUILDING.md) describes, copy the `inputstream.sabr` folder into Kodi's
`addons` folder (on Linux x86_64, CI's zip works too), restart Kodi, and enable it under
Settings > Add-ons > My add-ons > VideoPlayer InputStream.

## Using it from another add-on

Set the ListItem's path to the player response's `streamingData.serverAbrStreamingUrl`, choose inputstream.sabr,
and pass these properties:

| Property | Required | Value |
|---|---|---|
| `inputstream.sabr.ustreamer_config` | yes | `playerConfig.mediaCommonConfig.mediaUstreamerRequestConfig.videoPlaybackUstreamerConfig`, base64 as YouTube gives it |
| `inputstream.sabr.audio_format` | yes | the audio format as `itag:lastModified`, with `:xtags` when the format has them |
| `inputstream.sabr.video_format` | yes | the video format, the same way |
| `inputstream.sabr.client_name` | yes | the InnerTube client's numeric id (3 for ANDROID, 5 for IOS, ...) whose player response this is |
| `inputstream.sabr.client_version` | yes | that client's version |
| `inputstream.sabr.po_token` | no | a PO token, base64 |
| `inputstream.sabr.user_agent` | no | the User-Agent to send; use the client's own |

```python
item = xbmcgui.ListItem(path=streaming_data['serverAbrStreamingUrl'])
item.setProperty('inputstream', 'inputstream.sabr')
item.setProperty('inputstream.sabr.ustreamer_config', ustreamer_config)
item.setProperty('inputstream.sabr.audio_format', '140:1742703825691241')
item.setProperty('inputstream.sabr.video_format', '299:1742740964406625')
item.setProperty('inputstream.sabr.client_name', '3')
item.setProperty('inputstream.sabr.client_version', '20.10.38')
xbmcplugin.setResolvedUrl(handle, True, item)
```

The formats can be fragmented MP4 (`video/mp4` with `avc1` or `av01`, `audio/mp4` with `mp4a` or `ec-3`) or
WebM (`video/webm` with `vp9`, `audio/webm` with `opus`), each stream in either. The stream address is tied
to the IP address that asked for the player response, so the request has to come from the same device.
[tools/play.py](tools/play.py) is a working example.

## Layout

| Folder | Holds |
|---|---|
| `inputstream.sabr/` | the add-on's `addon.xml` template and its English strings (`resources/language`) |
| `src/` | the add-on: protocol, MP4 parsing and buffering in plain C++ (`sabr_core`), Kodi's API in `src/kodi/` |
| `tests/` | googletest suites for `sabr_core`, one file per module |
| `tools/` | `vero-build.sh` (build, test and install on a device over ssh), `play.py` (play a video through the add-on) |
| `docs/` | [BUILDING.md](docs/BUILDING.md): building, testing and CI; [DESIGN.md](docs/DESIGN.md): how it works |
| `research/` | the findings and probe scripts that led here; see its README |

## License

GPL-2.0-or-later; see [LICENSE](LICENSE).
