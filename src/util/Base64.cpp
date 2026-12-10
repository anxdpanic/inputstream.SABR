/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "Base64.h"

namespace sabr::util
{

namespace
{

constexpr int INVALID = -1;

/*! A character's six-bit value in either alphabet, or INVALID. */
int SextetValue(char c)
{
  if (c >= 'A' && c <= 'Z')
    return c - 'A';
  if (c >= 'a' && c <= 'z')
    return c - 'a' + 26;
  if (c >= '0' && c <= '9')
    return c - '0' + 52;
  if (c == '+' || c == '-')
    return 62;
  if (c == '/' || c == '_')
    return 63;
  return INVALID;
}

std::string_view WithoutPadding(std::string_view text)
{
  while (!text.empty() && text.back() == '=')
    text.remove_suffix(1);
  return text;
}

} // namespace

bool DecodeBase64(std::string_view text, std::vector<uint8_t>& out)
{
  const std::string_view body = WithoutPadding(text);
  if (body.size() % 4 == 1 || text.size() - body.size() > 2)
    return false;
  out.clear();
  out.reserve(body.size() * 3 / 4);
  uint32_t buffer = 0;
  int bits = 0;
  for (char c : body)
  {
    const int value = SextetValue(c);
    if (value == INVALID)
      return false;
    buffer = buffer << 6 | static_cast<uint32_t>(value);
    bits += 6;
    if (bits >= 8)
    {
      bits -= 8;
      out.push_back(static_cast<uint8_t>(buffer >> bits));
    }
  }
  return true;
}

} // namespace sabr::util
