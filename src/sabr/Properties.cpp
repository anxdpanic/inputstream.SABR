/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "Properties.h"

#include "util/Base64.h"
#include "util/PercentDecode.h"

#include <algorithm>
#include <charconv>
#include <iterator>

namespace sabr
{

namespace
{

constexpr const char* PREFIX = "inputstream.sabr.";

/*! Sets an error naming the property; returns false so callers can return it. */
bool PropertyError(ErrorKind kind, const char* name, Error& error)
{
  error = Error{kind, std::string(PREFIX) + name};
  return false;
}

/*! A property's value, or nullptr when the caller didn't set it (or set it empty). */
const std::string* Find(const std::map<std::string, std::string>& properties, const char* name)
{
  const auto found = properties.find(std::string(PREFIX) + name);
  return found == properties.end() || found->second.empty() ? nullptr : &found->second;
}

template<typename Number>
bool ParseNumber(std::string_view text, Number& value)
{
  const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
  return result.ec == std::errc() && result.ptr == text.data() + text.size() && !text.empty();
}

/*! Splits text at every separator; empty text gives no parts. */
std::vector<std::string> Split(const std::string& text, char separator)
{
  std::vector<std::string> parts;
  if (text.empty())
    return parts;
  size_t start = 0;
  for (size_t end; (end = text.find(separator, start)) != std::string::npos; start = end + 1)
    parts.push_back(text.substr(start, end - start));
  parts.push_back(text.substr(start));
  return parts;
}

bool ParseVideoCandidate(const std::string& text, VideoCandidate& candidate)
{
  const std::vector<std::string> fields = Split(text, '|');
  return fields.size() == 4 && ParseFormatId(fields[0], candidate.format) &&
         ParseNumber(fields[1], candidate.bitrate) && ParseNumber(fields[2], candidate.width) &&
         ParseNumber(fields[3], candidate.height);
}

void ReadTrackFlags(const std::string& flags, AudioTrack& track)
{
  track.isDefault = flags.find('d') != std::string::npos;
  track.original = flags.find('o') != std::string::npos;
  track.dubbed = flags.find('u') != std::string::npos;
}

bool ParseAudioTrack(const std::string& text, AudioTrack& track)
{
  const std::vector<std::string> fields = Split(text, '|');
  if ((fields.size() != 5 && fields.size() != 6) || !ParseFormatId(fields[0], track.format) ||
      !util::PercentDecode(fields[4], track.name))
    return false;
  if (fields.size() == 6 && !ParseNumber(fields[5], track.bitrate))
    return false;
  track.id = fields[1];
  track.language = fields[2];
  ReadTrackFlags(fields[3], track);
  return true;
}

/*! The optional bandwidth cap, a number of bits per second. */
bool ReadMaxBandwidth(const std::map<std::string, std::string>& properties,
                      uint64_t& maxBandwidth,
                      Error& error)
{
  const std::string* found = Find(properties, "max_bandwidth");
  if (!found || ParseNumber(*found, maxBandwidth))
    return true;
  return PropertyError(ErrorKind::PROPERTY_MALFORMED, "max_bandwidth", error);
}

/*! An optional address (reload_url, player_url), which must be http or https. */
bool ReadOptionalAddress(const std::map<std::string, std::string>& properties,
                         const char* name,
                         std::string& address,
                         Error& error)
{
  const std::string* found = Find(properties, name);
  if (!found)
    return true;
  if (found->rfind("http://", 0) != 0 && found->rfind("https://", 0) != 0)
    return PropertyError(ErrorKind::PROPERTY_MALFORMED, name, error);
  address = *found;
  return true;
}

bool HasTrack(const std::vector<AudioTrack>& tracks, const FormatId& format)
{
  return std::any_of(tracks.begin(), tracks.end(),
                     [&format](const AudioTrack& track) { return track.format == format; });
}

/*! The optional track list, which must include the starting audio format. */
bool ReadAudioTracks(const std::map<std::string, std::string>& properties,
                     const FormatId& start,
                     std::vector<AudioTrack>& tracks,
                     Error& error)
{
  const std::string* found = Find(properties, "audio_tracks");
  if (!found)
    return true;
  if (ParseAudioTracks(*found, tracks) && HasTrack(tracks, start))
    return true;
  return PropertyError(ErrorKind::PROPERTY_MALFORMED, "audio_tracks", error);
}

bool HasFormat(const std::vector<VideoCandidate>& candidates, const FormatId& format)
{
  return std::any_of(candidates.begin(), candidates.end(),
                     [&format](const VideoCandidate& candidate)
                     { return candidate.format == format; });
}

/*! The optional candidate list, which must include the starting video format. */
bool ReadVideoCandidates(const std::map<std::string, std::string>& properties,
                         const FormatId& start,
                         std::vector<VideoCandidate>& candidates,
                         Error& error)
{
  const std::string* found = Find(properties, "video_formats");
  if (!found)
    return true;
  if (ParseVideoCandidates(*found, candidates) && HasFormat(candidates, start))
    return true;
  return PropertyError(ErrorKind::PROPERTY_MALFORMED, "video_formats", error);
}

bool ReadRequired(const std::map<std::string, std::string>& properties,
                  const char* name,
                  std::string& value,
                  Error& error)
{
  const std::string* found = Find(properties, name);
  if (!found)
    return PropertyError(ErrorKind::PROPERTY_MISSING, name, error);
  value = *found;
  return true;
}

bool ReadBase64(const std::string& text,
                const char* name,
                std::vector<uint8_t>& value,
                Error& error)
{
  if (util::DecodeBase64(text, value))
    return true;
  return PropertyError(ErrorKind::PROPERTY_MALFORMED, name, error);
}

bool ReadFormat(const std::map<std::string, std::string>& properties,
                const char* name,
                FormatId& format,
                Error& error)
{
  std::string text;
  if (!ReadRequired(properties, name, text, error))
    return false;
  if (ParseFormatId(text, format))
    return true;
  return PropertyError(ErrorKind::PROPERTY_MALFORMED, name, error);
}

bool ReadClient(const std::map<std::string, std::string>& properties,
                ClientInfo& client,
                Error& error)
{
  std::string name;
  if (!ReadRequired(properties, "client_name", name, error) ||
      !ReadRequired(properties, "client_version", client.clientVersion, error))
    return false;
  if (ParseNumber(name, client.clientName))
    return true;
  return PropertyError(ErrorKind::PROPERTY_MALFORMED, "client_name", error);
}

bool ReadOptionalBase64(const std::map<std::string, std::string>& properties,
                        const char* name,
                        std::vector<uint8_t>& value,
                        Error& error)
{
  const std::string* found = Find(properties, name);
  return !found || ReadBase64(*found, name, value, error);
}

} // namespace

bool ParseFormatId(const std::string& text, FormatId& format)
{
  const size_t first = text.find(':');
  if (first == std::string::npos)
    return false;
  const size_t second = text.find(':', first + 1);
  const std::string_view view(text);
  format.xtags = second == std::string::npos ? "" : text.substr(second + 1);
  return ParseNumber(view.substr(0, first), format.itag) &&
         ParseNumber(view.substr(first + 1, second == std::string::npos ? std::string::npos
                                                                        : second - first - 1),
                     format.lastModified);
}

bool ParseVideoCandidates(const std::string& text, std::vector<VideoCandidate>& candidates)
{
  candidates.clear();
  for (const std::string& entry : Split(text, ','))
  {
    VideoCandidate candidate;
    if (!ParseVideoCandidate(entry, candidate))
      return false;
    candidates.push_back(candidate);
  }
  return !candidates.empty();
}

bool ParseAudioTracks(const std::string& text, std::vector<AudioTrack>& tracks)
{
  tracks.clear();
  for (const std::string& entry : Split(text, ','))
  {
    AudioTrack track;
    if (!ParseAudioTrack(entry, track))
      return false;
    tracks.push_back(track);
  }
  return !tracks.empty();
}

bool ReadProperties(const std::string& url,
                    const std::map<std::string, std::string>& properties,
                    PlaybackProperties& out,
                    Error& error)
{
  if (url.empty())
  {
    error = Error{ErrorKind::NO_ADDRESS, ""};
    return false;
  }
  out.session.url = url;
  std::string config;
  if (!ReadRequired(properties, "ustreamer_config", config, error) ||
      !ReadBase64(config, "ustreamer_config", out.session.ustreamerConfig, error) ||
      !ReadFormat(properties, "audio_format", out.session.audioFormat, error) ||
      !ReadFormat(properties, "video_format", out.session.videoFormat, error) ||
      !ReadClient(properties, out.session.client, error) ||
      !ReadOptionalBase64(properties, "po_token", out.session.poToken, error) ||
      !ReadVideoCandidates(properties, out.session.videoFormat, out.videoCandidates, error) ||
      !ReadAudioTracks(properties, out.session.audioFormat, out.audioTracks, error) ||
      !ReadMaxBandwidth(properties, out.maxBandwidth, error) ||
      !ReadOptionalAddress(properties, "reload_url", out.reloadUrl, error) ||
      !ReadOptionalAddress(properties, "player_url", out.playerUrl, error))
    return false;
  if (const std::string* agent = Find(properties, "user_agent"))
    out.userAgent = *agent;
  return true;
}

std::vector<AudioTrack> DistinctTracks(const std::vector<AudioTrack>& formats)
{
  std::vector<AudioTrack> tracks;
  for (const AudioTrack& format : formats)
  {
    const bool seen = std::any_of(tracks.begin(), tracks.end(), [&format](const AudioTrack& track)
                                  { return track.id == format.id; });
    if (!seen)
      tracks.push_back(format);
  }
  return tracks;
}

std::vector<AudioTrack> FormatsOfTrack(const std::vector<AudioTrack>& formats,
                                       const std::string& id)
{
  std::vector<AudioTrack> track;
  std::copy_if(formats.begin(), formats.end(), std::back_inserter(track),
               [&id](const AudioTrack& format) { return format.id == id; });
  return track;
}

} // namespace sabr
