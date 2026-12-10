/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include "net/Transport.h"

#include <string>

namespace sabr
{

/*!
 * \brief Sends SABR requests and reloads through Kodi's own HTTP stack (kodi::vfs::CFile over curl), so Kodi's proxy
 *        and network settings apply.
 */
class KodiTransport : public net::Transport
{
public:
  /*! \param userAgent The User-Agent to send; empty leaves Kodi's own. */
  explicit KodiTransport(std::string userAgent) : m_userAgent(std::move(userAgent)) {}

  std::unique_ptr<net::ResponseStream> Post(const std::string& url,
                                            const std::vector<uint8_t>& body) override;
  std::unique_ptr<net::ResponseStream> Get(const std::string& url) override;

private:
  std::string m_userAgent;
};

} // namespace sabr
