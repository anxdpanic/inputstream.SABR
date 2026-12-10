/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "InitSegment.h"

#include "Colour.h"
#include "Ebml.h"
#include "Ids.h"
#include "media/CodecProfile.h"

#include <cmath>
#include <map>
#include <string>

namespace sabr::webm
{

namespace
{

constexpr uint64_t DEFAULT_TIMECODE_SCALE = 1000000; // nanoseconds per tick
constexpr uint64_t NANOSECONDS = 1000000000;

/*! Kodi's name for a WebM codec id; empty for codecs the add-on doesn't hand to Kodi. */
std::string KodiCodec(const std::string& codecId)
{
  static const std::map<std::string, std::string> names{
      {"V_VP9", "vp9"},
      {"V_AV1", "av1"},
      {"A_OPUS", "opus"},
  };
  const auto name = names.find(codecId);
  return name == names.end() ? "" : name->second;
}

/*! An unsigned child's value, or `fallback` when the parent doesn't have it. */
uint64_t ChildUnsigned(const Element& parent, uint32_t id, uint64_t fallback)
{
  Element child;
  return FindChild(parent, id, child) ? ReadUnsigned(child) : fallback;
}

/*! Ticks per second from Info's TimecodeScale; 0 when it isn't a whole number. */
uint64_t TicksPerSecond(const Element& segment)
{
  Element info;
  const uint64_t scale = FindChild(segment, ID_INFO, info)
                             ? ChildUnsigned(info, ID_TIMECODE_SCALE, DEFAULT_TIMECODE_SCALE)
                             : DEFAULT_TIMECODE_SCALE;
  return scale && NANOSECONDS % scale == 0 ? NANOSECONDS / scale : 0;
}

void ReadVideo(const Element& entry, media::TrackInfo& track)
{
  Element video;
  if (!FindChild(entry, ID_VIDEO, video))
    return;
  track.width = static_cast<uint32_t>(ChildUnsigned(video, ID_PIXEL_WIDTH, 0));
  track.height = static_cast<uint32_t>(ChildUnsigned(video, ID_PIXEL_HEIGHT, 0));
  ReadColour(video, track.colour);
}

void ReadAudio(const Element& entry, media::TrackInfo& track)
{
  Element audio, frequency;
  if (!FindChild(entry, ID_AUDIO, audio))
    return;
  track.channels = static_cast<uint32_t>(ChildUnsigned(audio, ID_CHANNELS, 1));
  track.bitsPerSample = static_cast<uint32_t>(ChildUnsigned(audio, ID_BIT_DEPTH, 0));
  if (FindChild(audio, ID_SAMPLING_FREQUENCY, frequency))
    track.sampleRate = static_cast<uint32_t>(std::lround(ReadFloat(frequency)));
}

/*! The codec's profile from its CodecPrivate, for the codecs that carry one there. */
int ProfileOf(const media::TrackInfo& track)
{
  if (track.codec == "vp9")
    return media::Vp9Profile(track.extraData);
  if (track.codec == "av1")
    return media::Av1Profile(track.extraData);
  return -1;
}

void ReadCodec(const Element& entry, media::TrackInfo& track)
{
  Element codecId, codecPrivate;
  if (FindChild(entry, ID_CODEC_ID, codecId))
    track.codec = KodiCodec(ReadString(codecId));
  if (FindChild(entry, ID_CODEC_PRIVATE, codecPrivate))
    track.extraData = ReadBinary(codecPrivate);
  track.profile = ProfileOf(track);
}

media::TrackType TrackTypeOf(const Element& entry)
{
  switch (ChildUnsigned(entry, ID_TRACK_TYPE, 0))
  {
    case TRACK_TYPE_VIDEO:
      return media::TrackType::VIDEO;
    case TRACK_TYPE_AUDIO:
      return media::TrackType::AUDIO;
    default:
      return media::TrackType::UNKNOWN;
  }
}

/*! DefaultDuration (nanoseconds) in ticks; 0 when the track doesn't give one. */
uint32_t DefaultDurationTicks(const Element& entry, uint64_t ticksPerSecond)
{
  const uint64_t nanoseconds = ChildUnsigned(entry, ID_DEFAULT_DURATION, 0);
  return static_cast<uint32_t>((nanoseconds * ticksPerSecond + NANOSECONDS / 2) / NANOSECONDS);
}

void ReadTrackEntry(const Element& entry, uint64_t ticksPerSecond, media::TrackInfo& track)
{
  track.type = TrackTypeOf(entry);
  track.trackId = static_cast<uint32_t>(ChildUnsigned(entry, ID_TRACK_NUMBER, 0));
  track.timescale = static_cast<uint32_t>(ticksPerSecond);
  track.defaultSampleDuration = DefaultDurationTicks(entry, ticksPerSecond);
  ReadCodec(entry, track);
  ReadVideo(entry, track);
  ReadAudio(entry, track);
}

} // namespace

bool ParseInitSegment(const uint8_t* data, size_t size, media::TrackInfo& track)
{
  Element segment, tracks, entry;
  if (!FindElement(data, size, ID_SEGMENT, segment) || !FindChild(segment, ID_TRACKS, tracks) ||
      !FindChild(tracks, ID_TRACK_ENTRY, entry))
    return false;
  const uint64_t ticksPerSecond = TicksPerSecond(segment);
  if (ticksPerSecond == 0)
    return false;
  ReadTrackEntry(entry, ticksPerSecond, track);
  return true;
}

bool IsWebm(const uint8_t* data, size_t size)
{
  return size >= 4 && data[0] == 0x1A && data[1] == 0x45 && data[2] == 0xDF && data[3] == 0xA3;
}

} // namespace sabr::webm
