/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "PercentDecode.h"

namespace sabr::util
{

namespace
{

constexpr int INVALID = -1;

int HexValue(char c)
{
  if (c >= '0' && c <= '9')
    return c - '0';
  if (c >= 'a' && c <= 'f')
    return c - 'a' + 10;
  if (c >= 'A' && c <= 'F')
    return c - 'A' + 10;
  return INVALID;
}

/*! The byte a %XX escape at `pos` stands for, or INVALID. */
int EscapedByte(std::string_view text, size_t pos)
{
  if (pos + 2 >= text.size())
    return INVALID;
  const int high = HexValue(text[pos + 1]);
  const int low = HexValue(text[pos + 2]);
  return high == INVALID || low == INVALID ? INVALID : high * 16 + low;
}

} // namespace

bool PercentDecode(std::string_view text, std::string& out)
{
  out.clear();
  out.reserve(text.size());
  for (size_t pos = 0; pos < text.size(); ++pos)
  {
    if (text[pos] != '%')
    {
      out.push_back(text[pos]);
      continue;
    }
    const int byte = EscapedByte(text, pos);
    if (byte == INVALID)
      return false;
    out.push_back(static_cast<char>(byte));
    pos += 2;
  }
  return true;
}

} // namespace sabr::util
