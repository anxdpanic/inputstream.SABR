/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>

/*!
 * \file
 * \brief Builds small EBML byte strings for the tests: elements with ids, sizes and typed values.
 */

namespace webmtest
{

using Bytes = std::vector<uint8_t>;

inline Bytes Cat(std::initializer_list<Bytes> parts)
{
  Bytes out;
  for (const Bytes& part : parts)
    out.insert(out.end(), part.begin(), part.end());
  return out;
}

/*! An element id as written (marker bit included), 1 to 4 bytes. */
inline Bytes Id(uint32_t id)
{
  Bytes out;
  for (int shift = 24; shift >= 0; shift -= 8)
  {
    if (id >> shift || !out.empty())
      out.push_back(static_cast<uint8_t>(id >> shift));
  }
  return out;
}

/*! A size vint in its shortest form (up to 2^56 - 2). */
inline Bytes Size(uint64_t size)
{
  for (size_t length = 1; length <= 8; ++length)
  {
    if (size < (uint64_t{1} << (7 * length)) - 1)
    {
      Bytes out(length);
      for (size_t i = 0; i < length; ++i)
        out[length - 1 - i] = static_cast<uint8_t>(size >> (8 * i));
      out[0] |= static_cast<uint8_t>(0x80 >> (length - 1));
      return out;
    }
  }
  return {};
}

inline Bytes MakeElement(uint32_t id, const Bytes& payload)
{
  return Cat({Id(id), Size(payload.size()), payload});
}

/*! An element whose size field claims `claimed` bytes, whatever the payload is. */
inline Bytes MakeElementClaiming(uint32_t id, uint64_t claimed, const Bytes& payload)
{
  return Cat({Id(id), Size(claimed), payload});
}

inline Bytes MakeUnsigned(uint32_t id, uint64_t value)
{
  Bytes payload;
  for (int shift = 56; shift >= 0; shift -= 8)
  {
    if (value >> shift || !payload.empty() || shift == 0)
      payload.push_back(static_cast<uint8_t>(value >> shift));
  }
  return MakeElement(id, payload);
}

inline Bytes MakeFloat(uint32_t id, float value)
{
  uint32_t bits;
  std::memcpy(&bits, &value, sizeof(bits));
  return MakeElement(id, {static_cast<uint8_t>(bits >> 24), static_cast<uint8_t>(bits >> 16),
                          static_cast<uint8_t>(bits >> 8), static_cast<uint8_t>(bits)});
}

inline Bytes MakeString(uint32_t id, const std::string& value)
{
  return MakeElement(id, Bytes(value.begin(), value.end()));
}

} // namespace webmtest
