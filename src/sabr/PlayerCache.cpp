/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "PlayerCache.h"

#include <fstream>
#include <iterator>
#include <utility>

namespace sabr
{

namespace
{

/*! The first line of a kept file: the version it was prepared from. */
std::string VersionLine(const std::string& version)
{
  return "// player " + version + "\n";
}

bool IsFileNameCharacter(char c)
{
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' ||
         c == '_';
}

} // namespace

std::string PlayerVersion(const std::string& playerUrl)
{
  static const std::string MARKER = "/s/player/";
  const size_t at = playerUrl.find(MARKER);
  if (at == std::string::npos)
    return {};
  const size_t start = at + MARKER.size();
  const size_t end = playerUrl.find('/', start);
  if (end == std::string::npos)
    return {};
  return playerUrl.substr(start, end - start);
}

std::string PlayerVariant(const std::string& playerUrl)
{
  const std::string path = playerUrl.substr(0, playerUrl.find_first_of("?#"));
  std::string name = path.substr(path.rfind('/') + 1);
  if (name.size() > 3 && name.compare(name.size() - 3, 3, ".js") == 0)
    name.resize(name.size() - 3);
  for (char c : name)
  {
    if (!IsFileNameCharacter(c))
      return {};
  }
  return name;
}

PlayerCache::PlayerCache(std::string folder) : m_folder(std::move(folder))
{
}

bool PlayerCache::Load(const std::string& playerUrl, std::string& preprocessed) const
{
  const std::string file = FileFor(playerUrl);
  if (file.empty())
    return false;
  std::ifstream in(file, std::ios::binary);
  std::string first;
  if (!in || !std::getline(in, first) || first + "\n" != VersionLine(PlayerVersion(playerUrl)))
    return false;
  preprocessed.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
  return !preprocessed.empty();
}

bool PlayerCache::Store(const std::string& playerUrl, const std::string& preprocessed) const
{
  const std::string file = FileFor(playerUrl);
  if (file.empty())
    return false;
  std::ofstream out(file, std::ios::binary | std::ios::trunc);
  out << VersionLine(PlayerVersion(playerUrl)) << preprocessed;
  return static_cast<bool>(out.flush());
}

std::string PlayerCache::FileFor(const std::string& playerUrl) const
{
  const std::string variant = PlayerVariant(playerUrl);
  if (variant.empty() || PlayerVersion(playerUrl).empty() || m_folder.empty())
    return {};
  const char last = m_folder.back();
  return m_folder + (last == '/' || last == '\\' ? "" : "/") + variant + ".js";
}

} // namespace sabr
