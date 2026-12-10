# How inputstream.sabr works

## The problem

YouTube streams over SABR (server ABR) to its own players: instead of fetching segments from fixed addresses
as DASH does, the player POSTs a `VideoPlaybackAbrRequest` (protobuf) to one `serverAbrStreamingUrl` and gets
back a UMP stream (YouTube's framing) carrying whichever segments the server decided to send next. Some
clients get no other kind of address, so Kodi, which only knows DASH, HLS and plain files, can't play them.

inputstream.sabr is a Kodi InputStream add-on that speaks SABR and demuxes the segments itself, handing Kodi
ready packets. The calling add-on keeps everything YouTube-specific above the stream (player requests,
sign-in, format choice); see the README for the properties it passes.

## Layers

```
 Kodi VideoPlayer
      │  Open / GetStream / DemuxRead / DemuxSeekTime            src/kodi/   (the only Kodi-dependent code)
      ▼
 CInputStream ──────────────── KodiTransport (POST via kodi::vfs::CFile)
      │                                 ▲
      ▼                                 │ net::Transport
 player::Downloader (own thread) ── Session ── UMP PartParser ── SABR Messages / Request
      │                                 │                           └── protobuf Reader / Writer
      │                                 ▼ SegmentSink
      └──────────────────────────► demux::Demuxer ── TrackBuffer ── mp4 InitSegment / Fragment / Boxes
```

Everything outside `src/kodi/` is plain C++17 in the `sabr_core` library, tested on its own with googletest.

| Module | Job |
|---|---|
| `protobuf/Writer`, `Reader` | protobuf wire format: write varint, bytes, string and message fields; read fields one at a time |
| `ump/PartParser` | split the reply body into UMP parts as bytes arrive (UMP's varint has its length in the first byte's leading one bits) |
| `sabr/Messages` | decode the parts the add-on acts on: media header, format metadata, request policy, redirect, error, seek, protection status, context update and sending policy |
| `sabr/Request` | encode `VideoPlaybackAbrRequest`: client ABR state, formats initialized and held, ustreamer config, selected formats, streamer context |
| `sabr/FormatState` | per format: metadata, whether the init segment arrived, the run of segments held (reported back as a `BufferedRange`) |
| `sabr/ContextStore` | the SABR contexts the server hands out and which of them to send back |
| `sabr/Session` | one request at a time: build it, send it, read the reply, reassemble segments, keep the cookie, contexts, redirect, backoff and readahead target |
| `sabr/Properties` | turn the caller's ListItem properties into the session's configuration |
| `player/Downloader` | run the session on its own thread, ahead of playback by the server's readahead target, with retries |
| `mp4/Boxes`, `InitSegment`, `Fragment` | fragmented MP4: box walking, the track's codec and extradata, each sample's times and bytes |
| `demux/TrackBuffer`, `Demuxer` | packets per stream in microseconds; hand them out in decode order across audio and video |
| `kodi/InputStream`, `KodiTransport`, `Addon` | Kodi's InputStream API, HTTP through Kodi, the add-on entry point |

## One request

1. `Session::BuildRequest` reports the player time, the formats whose init segments arrived, one
   `BufferedRange` per format (the run of segments held since playback started or moved), the ustreamer config
   from the player response, the selected audio and video formats, and the streamer context: client name and
   version, PO token if any, the playback cookie and the SABR contexts to send.
2. `KodiTransport` POSTs it to the SABR address with `&rn=<request number>&ump=1&srfvp=1&alr=yes` added.
3. The reply is read in 64 KB chunks into the UMP parser. Each part is handled as it completes:
   - `MEDIA_HEADER` opens a segment under its header id, `MEDIA` parts append its bytes, `MEDIA_END` hands it to
     the sink: an init segment once per format, a media segment only if it isn't already held.
   - `FORMAT_INITIALIZATION_METADATA` gives a format's length and last segment number.
   - `NEXT_REQUEST_POLICY` sets the readahead target, the backoff before the next request and the cookie.
   - `SABR_REDIRECT` moves later requests to another address; `SABR_SEEK` moves playback.
   - `SABR_CONTEXT_UPDATE` and `SABR_CONTEXT_SENDING_POLICY` update the contexts.
   - `SABR_ERROR`, `RELOAD_PLAYER_RESPONSE` and `STREAM_PROTECTION_STATUS` 3 (attestation required) stop playback.
4. A failed request or a reply cut short is retried (three times, with growing pauses); the rest is fatal.

Segment times come from each media header's time range (ticks at a timescale): YouTube leaves the header's
millisecond fields out.

## Threads

- **Kodi's demux thread** calls `DemuxRead`, which waits up to 100 ms on the Demuxer for the next packet and
  otherwise returns an empty packet so Kodi keeps polling. Each packet handed over updates the player time.
- **The download thread** (`Downloader::Run`) requests while the formats are held less than the readahead
  target past the player time, waits the server's backoff, and marks the Demuxer ended when the video is
  complete or playback can't continue.
- The Demuxer is the only object both threads touch; a mutex and a condition variable guard it. Seeking stops
  the download thread first, so the Session itself is only ever used by one thread.

## Demuxing

SABR segments are fragmented MP4 (`moof` + `mdat`), so the add-on demuxes them itself rather than handing Kodi a
byte stream: the init segment gives each track's codec and extradata (`avcC`, `av1C`, or the AudioSpecificConfig
from `esds`), and each media segment's `tfhd`/`tfdt`/`trun` give every sample's decode and presentation time,
duration, sync flag and bytes. Packets go to Kodi in decode order across both streams, each only once the other
stream has a later packet queued (or has ended), so audio and video stay interleaved.

## Limits of this version

- Fragmented MP4 only: H.264, AV1, AAC and E-AC-3. WebM formats (VP9, Opus) need a WebM demuxer.
- VOD only: live streams' SABR (live metadata, sequence-based requests) isn't handled.
- One audio and one video format for the whole playback; no switching between qualities.
- No PO token generation: one is sent when the caller has it. Clients whose SABR addresses require
  attestation stop with an error saying so.
- A seek waits for the request in flight to finish before the download restarts.
- Compressed (gzip) segments and encrypted formats are refused.
