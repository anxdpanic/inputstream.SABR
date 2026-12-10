/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include <cstdint>
#include <initializer_list>
#include <string>
#include <vector>

/*!
 * \file
 * \brief Builds small MP4 byte strings for the tests: big-endian numbers, boxes and full boxes.
 */

namespace mp4test
{

using Bytes = std::vector<uint8_t>;

inline Bytes BigEndian(uint64_t value, size_t width)
{
  Bytes out(width);
  for (size_t i = 0; i < width; ++i)
    out[width - 1 - i] = static_cast<uint8_t>(value >> (8 * i));
  return out;
}

inline Bytes U16(uint16_t value)
{
  return BigEndian(value, 2);
}

inline Bytes U32(uint32_t value)
{
  return BigEndian(value, 4);
}

inline Bytes U64(uint64_t value)
{
  return BigEndian(value, 8);
}

inline Bytes Zeros(size_t count)
{
  return Bytes(count, 0);
}

inline Bytes Cat(std::initializer_list<Bytes> parts)
{
  Bytes out;
  for (const Bytes& part : parts)
    out.insert(out.end(), part.begin(), part.end());
  return out;
}

inline Bytes MakeBox(const std::string& type, const Bytes& payload)
{
  Bytes out = U32(static_cast<uint32_t>(8 + payload.size()));
  out.insert(out.end(), type.begin(), type.end());
  out.insert(out.end(), payload.begin(), payload.end());
  return out;
}

inline Bytes MakeFullBox(const std::string& type,
                         uint8_t version,
                         uint32_t flags,
                         const Bytes& payload)
{
  return MakeBox(type, Cat({{version}, BigEndian(flags, 3), payload}));
}

} // namespace mp4test
