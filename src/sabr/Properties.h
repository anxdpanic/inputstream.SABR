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

/*!
 * \brief One audio format of a track (a language, original or dubbed). A track can have several
 *        formats, of other qualities or codecs, sharing its id.
 */
struct AudioTrack
{
  FormatId format;
  /*! Bits per second; 0 when the caller didn't say. */
  uint32_t bitrate = 0;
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
  /*! The player script to solve the address's `n` with (see NResolver.h); empty when it gave none. */
  std::string playerUrl;
};

/*!
 * \brief Reads the ListItem properties a caller sets, as Kodi hands them over (`inputstream.sabr.*`).
 *
 * | Property | Value |
 * |---|---|
 * | `ustreamer_config` | the player response's videoPlaybackUstreamerConfig, base64 (required) |
 * | `audio_format`, `video_format` | `itag:lastModified[:xtags]` (required) |
 * | `audio_tracks` | audio formats, comma-separated, each `itag:lastModified[:xtags]\|trackId\|language\|flags\|name[\|bitrate]`, flags any of d (default), o (original), u (dubbed), the name percent-encoded; several may share a track id; including `audio_format` (optional) |
 * | `video_formats` | video formats to switch among, comma-separated, each `itag:lastModified[:xtags]\|bitrate\|width\|height`, including `video_format` (optional) |
 * | `client_name`, `client_version` | the InnerTube client the address was issued to (required) |
 * | `max_bandwidth` | the most bandwidth the quality choice may use, bits per second (optional) |
 * | `po_token` | a PO token, base64 (optional) |
 * | `reload_url` | an http(s) address to GET for a fresh SABR address and config (optional; see Reload.h) |
 * | `player_url` | the address of the player script the SABR address was issued with, to solve its `n` (optional; see NResolver.h) |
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
 * \brief Reads a comma-separated list of `itag:lastModified[:xtags]|trackId|language|flags|name[|bitrate]`.
 * \return false when an entry hasn't five or six fields, its format or bitrate is malformed, or its name
 *         isn't valid percent-encoding.
 */
bool ParseAudioTracks(const std::string& text, std::vector<AudioTrack>& tracks);

/*! \brief The tracks among audio formats: the first format of each track id, in order. */
std::vector<AudioTrack> DistinctTracks(const std::vector<AudioTrack>& formats);

/*! \brief The formats of one track, in the caller's order. */
std::vector<AudioTrack> FormatsOfTrack(const std::vector<AudioTrack>& formats,
                                       const std::string& id);

} // namespace sabr
