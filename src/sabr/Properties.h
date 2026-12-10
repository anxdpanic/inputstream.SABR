/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include "Error.h"
#include "Session.h"

#include <map>
#include <string>

namespace sabr
{

/*! \brief A video format the add-on may switch to, with what choosing among them needs. */
struct VideoCandidate
{
  FormatId format;
  uint32_t bitrate = 0;
  uint32_t width = 0;
  uint32_t height = 0;
};

/*! \brief One audio track (a language, original or dubbed) and the format that plays it. */
struct AudioTrack
{
  FormatId format;
  /*! YouTube's track id, e.g. "en.4" (an audioTrack's id). */
  std::string id;
  /*! The language as a BCP 47 tag or ISO 639 code, e.g. "en" or "en-US". */
  std::string language;
  std::string name;
  bool isDefault = false;
  bool original = false;
  bool dubbed = false;
};

/*! \brief Everything the calling add-on passed for one playback. */
struct PlaybackProperties
{
  SessionConfig session;
  std::string userAgent;
  /*! The video formats to choose among; empty when the caller passed only one. */
  std::vector<VideoCandidate> videoCandidates;
  /*! The most bandwidth the quality choice may use, in bits per second; 0 for no limit. */
  uint64_t maxBandwidth = 0;
  /*! The audio tracks to offer; empty when the caller passed only one audio format. */
  std::vector<AudioTrack> audioTracks;
  /*! The caller's address to GET for a reload; empty when it gave none. */
  std::string reloadUrl;
};

/*!
 * \brief Reads the ListItem properties a caller sets, as Kodi hands them over (`inputstream.sabr.*`).
 *
 * | Property | Value |
 * |---|---|
 * | `ustreamer_config` | the player response's videoPlaybackUstreamerConfig, base64 (required) |
 * | `audio_format`, `video_format` | `itag:lastModified[:xtags]` (required) |
 * | `audio_tracks` | audio tracks, comma-separated, each `itag:lastModified[:xtags]\|trackId\|language\|flags\|name`, flags any of d (default), o (original), u (dubbed), the name percent-encoded, including `audio_format` (optional) |
 * | `video_formats` | video formats to switch among, comma-separated, each `itag:lastModified[:xtags]\|bitrate\|width\|height`, including `video_format` (optional) |
 * | `client_name`, `client_version` | the InnerTube client the address was issued to (required) |
 * | `max_bandwidth` | the most bandwidth the quality choice may use, bits per second (optional) |
 * | `po_token` | a PO token, base64 (optional) |
 * | `reload_url` | an http(s) address to GET for a fresh SABR address and config (optional; see Reload.h) |
 * | `user_agent` | the User-Agent to send (optional) |
 *
 * \param url The SABR address (the ListItem's path).
 * \param error Set when reading fails: the property missing or malformed, or that there is no address.
 * \return false when a required property is missing or a value is malformed.
 */
bool ReadProperties(const std::string& url,
                    const std::map<std::string, std::string>& properties,
                    PlaybackProperties& out,
                    Error& error);

/*! \brief Reads `itag:lastModified[:xtags]`; false when the itag or lastModified isn't a number. */
bool ParseFormatId(const std::string& text, FormatId& format);

/*!
 * \brief Reads a comma-separated list of `itag:lastModified[:xtags]|bitrate|width|height`.
 * \return false when an entry hasn't four fields or a field isn't what it should be.
 */
bool ParseVideoCandidates(const std::string& text, std::vector<VideoCandidate>& candidates);

/*!
 * \brief Reads a comma-separated list of `itag:lastModified[:xtags]|trackId|language|flags|name`.
 * \return false when an entry hasn't five fields, its format is malformed, or its name isn't valid
 *         percent-encoding.
 */
bool ParseAudioTracks(const std::string& text, std::vector<AudioTrack>& tracks);

} // namespace sabr
