/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "NResolver.h"

#include "net/ReadBody.h"
#include "net/Transport.h"
#include "util/NParam.h"

#include <utility>

namespace sabr
{

namespace
{

/*! A player script is about 2.5 MB; this leaves room for it to grow. */
constexpr size_t PLAYER_LIMIT = size_t{16} << 20;

} // namespace

NResolver::NResolver(SolverScripts scripts,
                     PlayerCache cache,
                     net::Transport& transport,
                     std::string playerUrl,
                     std::function<void()> preparing)
  : m_scripts(std::move(scripts)),
    m_cache(std::move(cache)),
    m_transport(transport),
    m_playerUrl(std::move(playerUrl)),
    m_preparing(std::move(preparing))
{
}

bool NResolver::Resolve(const std::string& url, std::string& resolved, std::string& error)
{
  const std::string challenge = util::NOf(url);
  if (challenge.empty())
  {
    resolved = url;
    return true;
  }
  std::lock_guard<std::mutex> lock(m_mutex);
  std::string answer;
  if (!Answer(challenge, answer, error))
    return false;
  resolved = util::WithN(url, answer);
  return true;
}

/*! The answer to a challenge: remembered, or solved against the prepared player. */
bool NResolver::Answer(const std::string& challenge, std::string& answer, std::string& error)
{
  const auto known = m_answers.find(challenge);
  if (known != m_answers.end())
  {
    answer = known->second;
    return true;
  }
  if (!EnsurePrepared(error) || !SolveN(m_scripts, m_preprocessed, challenge, answer, error))
    return false;
  m_answers.emplace(challenge, answer);
  return true;
}

/*! Has the prepared player in memory: from the cache, else fetched and prepared, then kept. */
bool NResolver::EnsurePrepared(std::string& error)
{
  if (!m_preprocessed.empty() || m_cache.Load(m_playerUrl, m_preprocessed))
    return true;
  std::string player;
  if (!FetchPlayer(player, error))
    return false;
  if (m_preparing)
    m_preparing();
  if (!PreparePlayer(m_scripts, player, m_preprocessed, error))
    return false;
  m_cache.Store(m_playerUrl, m_preprocessed);
  return true;
}

bool NResolver::FetchPlayer(std::string& player, std::string& error)
{
  std::unique_ptr<net::ResponseStream> response = m_transport.Get(m_playerUrl);
  if (!response || !net::ReadBody(*response, PLAYER_LIMIT, player) || player.empty())
  {
    error = "the player script couldn't be fetched";
    return false;
  }
  return true;
}

} // namespace sabr
