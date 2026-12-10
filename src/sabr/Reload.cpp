/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "Reload.h"

#include "net/ReadBody.h"
#include "util/Base64.h"
#include "util/Query.h"

#include <charconv>
#include <map>

namespace sabr
{

namespace
{

/*! Percent-encodes everything but RFC 3986's unreserved characters. */
std::string PercentEncode(const std::string& text)
{
  static constexpr char HEX[] = "0123456789ABCDEF";
  std::string out;
  for (unsigned char c : text)
  {
    const bool unreserved = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                            (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~';
    if (unreserved)
    {
      out.push_back(static_cast<char>(c));
      continue;
    }
    out.push_back('%');
    out.push_back(HEX[c >> 4]);
    out.push_back(HEX[c & 0x0F]);
  }
  return out;
}

// A reload reply holds an address and a config of a few kilobytes.
constexpr size_t MAX_REPLY = 1024 * 1024;

const char* ReasonName(ReloadReason reason)
{
  return reason == ReloadReason::REQUESTED ? "requested" : "expired";
}

/*! A value from the reply, or nullptr when it's missing or empty. */
const std::string* Value(const std::map<std::string, std::string>& values, const char* name)
{
  const auto found = values.find(name);
  return found == values.end() || found->second.empty() ? nullptr : &found->second;
}

} // namespace

int64_t AddressExpiry(const std::string& url)
{
  std::map<std::string, std::string> query;
  if (!util::ParseQuery(util::QueryOf(url), query))
    return 0;
  const std::string* expire = Value(query, "expire");
  int64_t seconds = 0;
  if (!expire ||
      std::from_chars(expire->data(), expire->data() + expire->size(), seconds).ec != std::errc())
    return 0;
  return seconds;
}

std::string ReloadRequestUrl(const std::string& reloadUrl,
                             ReloadReason reason,
                             const std::string& token)
{
  std::string url = reloadUrl;
  url += url.find('?') == std::string::npos ? '?' : '&';
  url += "reason=";
  url += ReasonName(reason);
  if (!token.empty())
    url += "&token=" + PercentEncode(token);
  return url;
}

bool ParseReloadReply(const std::string& body, ReloadInfo& info)
{
  std::map<std::string, std::string> values;
  if (!util::ParseQuery(body, values))
    return false;
  const std::string* url = Value(values, "url");
  const std::string* config = Value(values, "ustreamer_config");
  const std::string* token = Value(values, "po_token");
  if (!url || !config || !util::DecodeBase64(*config, info.ustreamerConfig))
    return false;
  info.url = *url;
  info.poToken.clear();
  return !token || util::DecodeBase64(*token, info.poToken);
}

bool RequestReload(net::Transport& transport,
                   const std::string& reloadUrl,
                   ReloadReason reason,
                   const std::string& token,
                   ReloadInfo& info)
{
  const std::unique_ptr<net::ResponseStream> reply =
      transport.Get(ReloadRequestUrl(reloadUrl, reason, token));
  std::string body;
  return reply && net::ReadBody(*reply, MAX_REPLY, body) && ParseReloadReply(body, info);
}

} // namespace sabr
