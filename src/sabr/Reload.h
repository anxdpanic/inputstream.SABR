/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include "net/Transport.h"

#include <cstdint>
#include <string>
#include <vector>

/*!
 * \file
 * \brief Refreshing a playback's SABR address from the calling add-on.
 *
 * A SABR address stops working when it expires (its `expire` parameter, a few hours after the player
 * response), and the server can ask for a fresh player response at any time (RELOAD_PLAYER_RESPONSE). The
 * add-on can't make player requests itself, so the caller gives it a reload address to GET, and answers
 * with a fresh player response's SABR address and ustreamer config.
 */

namespace sabr
{

/*! \brief Why the add-on asks for a reload. */
enum class ReloadReason
{
  /*! The address expires soon, or requests to it fail. */
  EXPIRED,
  /*! The server sent RELOAD_PLAYER_RESPONSE. */
  REQUESTED,
};

/*! \brief What a reload gives: the fresh player response's SABR address and ustreamer config. */
struct ReloadInfo
{
  std::string url;
  std::vector<uint8_t> ustreamerConfig;
  /*! A fresh PO token, when the caller has one; empty keeps the one playback has. */
  std::vector<uint8_t> poToken;
};

/*! \brief When a SABR address expires: its `expire` parameter in Unix seconds; 0 when it has none. */
int64_t AddressExpiry(const std::string& url);

/*!
 * \brief The address to GET for a reload: the caller's reload address with `reason=expired` or
 *        `reason=requested` added, and `token=` with the server's reload token when there is one.
 */
std::string ReloadRequestUrl(const std::string& reloadUrl,
                             ReloadReason reason,
                             const std::string& token);

/*!
 * \brief Reads the caller's reply to a reload, form-encoded: `url` (the SABR address) and
 *        `ustreamer_config` (base64) required, `po_token` (base64) optional.
 * \return false when either required value is missing, or a value isn't what it should be.
 */
bool ParseReloadReply(const std::string& body, ReloadInfo& info);

/*!
 * \brief Asks the caller for a reload: GETs its reload address and reads the reply.
 * \return false when the request fails or the reply can't be read.
 */
bool RequestReload(net::Transport& transport,
                   const std::string& reloadUrl,
                   ReloadReason reason,
                   const std::string& token,
                   ReloadInfo& info);

} // namespace sabr
