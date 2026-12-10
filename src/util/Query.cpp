/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "Query.h"

#include "PercentDecode.h"

namespace sabr::util
{

namespace
{

/*! Reads one `name=value` pair into `values`, unless the name is already there. */
bool AddPair(std::string_view pair, std::map<std::string, std::string>& values)
{
  const size_t equals = pair.find('=');
  std::string name;
  std::string value;
  if (!PercentDecode(pair.substr(0, equals), name))
    return false;
  if (equals != std::string_view::npos && !PercentDecode(pair.substr(equals + 1), value))
    return false;
  values.emplace(std::move(name), std::move(value));
  return true;
}

} // namespace

bool ParseQuery(std::string_view text, std::map<std::string, std::string>& values)
{
  values.clear();
  while (!text.empty())
  {
    const size_t end = text.find('&');
    const std::string_view pair = text.substr(0, end);
    if (!pair.empty() && !AddPair(pair, values))
      return false;
    text = end == std::string_view::npos ? std::string_view() : text.substr(end + 1);
  }
  return true;
}

std::string_view QueryOf(std::string_view url)
{
  const size_t question = url.find('?');
  if (question == std::string_view::npos)
    return {};
  const std::string_view query = url.substr(question + 1);
  return query.substr(0, query.find('#'));
}

} // namespace sabr::util
