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

/*! \brief Everything the calling add-on passed for one playback. */
struct PlaybackProperties
{
  SessionConfig session;
  std::string userAgent;
};

/*!
 * \brief Reads the ListItem properties a caller sets, as Kodi hands them over (`inputstream.sabr.*`).
 *
 * | Property | Value |
 * |---|---|
 * | `ustreamer_config` | the player response's videoPlaybackUstreamerConfig, base64 (required) |
 * | `audio_format`, `video_format` | `itag:lastModified[:xtags]` (required) |
 * | `client_name`, `client_version` | the InnerTube client the address was issued to (required) |
 * | `po_token` | a PO token, base64 (optional) |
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

} // namespace sabr
