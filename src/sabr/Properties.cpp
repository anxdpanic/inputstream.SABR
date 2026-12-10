/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "Properties.h"

#include "util/Base64.h"

#include <charconv>

namespace sabr
{

namespace
{

constexpr const char* PREFIX = "inputstream.sabr.";

/*! A property's value, or nullptr when the caller didn't set it (or set it empty). */
const std::string* Find(const std::map<std::string, std::string>& properties, const char* name)
{
  const auto found = properties.find(std::string(PREFIX) + name);
  return found == properties.end() || found->second.empty() ? nullptr : &found->second;
}

template<typename Number>
bool ParseNumber(std::string_view text, Number& value)
{
  const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
  return result.ec == std::errc() && result.ptr == text.data() + text.size() && !text.empty();
}

bool ReadRequired(const std::map<std::string, std::string>& properties,
                  const char* name,
                  std::string& value,
                  std::string& error)
{
  const std::string* found = Find(properties, name);
  if (!found)
  {
    error = std::string("missing ") + PREFIX + name;
    return false;
  }
  value = *found;
  return true;
}

bool ReadBase64(const std::string& text,
                const char* name,
                std::vector<uint8_t>& value,
                std::string& error)
{
  if (util::DecodeBase64(text, value))
    return true;
  error = std::string(PREFIX) + name + " isn't base64";
  return false;
}

bool ReadFormat(const std::map<std::string, std::string>& properties,
                const char* name,
                FormatId& format,
                std::string& error)
{
  std::string text;
  if (!ReadRequired(properties, name, text, error))
    return false;
  if (ParseFormatId(text, format))
    return true;
  error = std::string(PREFIX) + name + " isn't itag:lastModified[:xtags]";
  return false;
}

bool ReadClient(const std::map<std::string, std::string>& properties,
                ClientInfo& client,
                std::string& error)
{
  std::string name;
  if (!ReadRequired(properties, "client_name", name, error) ||
      !ReadRequired(properties, "client_version", client.clientVersion, error))
    return false;
  if (ParseNumber(name, client.clientName))
    return true;
  error = std::string(PREFIX) + "client_name isn't a number";
  return false;
}

bool ReadOptionalBase64(const std::map<std::string, std::string>& properties,
                        const char* name,
                        std::vector<uint8_t>& value,
                        std::string& error)
{
  const std::string* found = Find(properties, name);
  return !found || ReadBase64(*found, name, value, error);
}

} // namespace

bool ParseFormatId(const std::string& text, FormatId& format)
{
  const size_t first = text.find(':');
  if (first == std::string::npos)
    return false;
  const size_t second = text.find(':', first + 1);
  const std::string_view view(text);
  format.xtags = second == std::string::npos ? "" : text.substr(second + 1);
  return ParseNumber(view.substr(0, first), format.itag) &&
         ParseNumber(view.substr(first + 1, second == std::string::npos ? std::string::npos
                                                                        : second - first - 1),
                     format.lastModified);
}

bool ReadProperties(const std::string& url,
                    const std::map<std::string, std::string>& properties,
                    PlaybackProperties& out,
                    std::string& error)
{
  if (url.empty())
  {
    error = "no SABR address";
    return false;
  }
  out.session.url = url;
  std::string config;
  if (!ReadRequired(properties, "ustreamer_config", config, error) ||
      !ReadBase64(config, "ustreamer_config", out.session.ustreamerConfig, error) ||
      !ReadFormat(properties, "audio_format", out.session.audioFormat, error) ||
      !ReadFormat(properties, "video_format", out.session.videoFormat, error) ||
      !ReadClient(properties, out.session.client, error) ||
      !ReadOptionalBase64(properties, "po_token", out.session.poToken, error))
    return false;
  if (const std::string* agent = Find(properties, "user_agent"))
    out.userAgent = *agent;
  return true;
}

} // namespace sabr
