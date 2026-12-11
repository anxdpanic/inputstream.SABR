/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include "NSolver.h"
#include "PlayerCache.h"

#include <functional>
#include <map>
#include <mutex>
#include <string>

namespace sabr
{

namespace net
{
class Transport;
}

/*!
 * \brief Solves the `n` in the stream addresses of one playback, with the player script the caller named
 *        (`inputstream.sabr.player_url`).
 *
 * The player is prepared once (see NSolver.h): from memory, else from the PlayerCache, else fetched and
 * prepared, the slow step, which the `preparing` callback announces. Answers are remembered per challenge.
 */
class NResolver
{
public:
  NResolver(SolverScripts scripts,
            PlayerCache cache,
            net::Transport& transport,
            std::string playerUrl,
            std::function<void()> preparing);

  /*!
   * \brief The address with its `n` solved; the address unchanged when it has no `n`.
   * \return false, with `error` set, when the player can't be fetched or prepared, or `n` can't be solved.
   */
  bool Resolve(const std::string& url, std::string& resolved, std::string& error);

private:
  bool EnsurePrepared(std::string& error);
  bool FetchPlayer(std::string& player, std::string& error);
  bool Answer(const std::string& challenge, std::string& answer, std::string& error);

  SolverScripts m_scripts;
  PlayerCache m_cache;
  net::Transport& m_transport;
  std::string m_playerUrl;
  std::function<void()> m_preparing;
  std::mutex m_mutex;
  std::string m_preprocessed;
  std::map<std::string, std::string> m_answers;
};

} // namespace sabr
