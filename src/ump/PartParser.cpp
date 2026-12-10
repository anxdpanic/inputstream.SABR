/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "PartParser.h"

namespace sabr::ump
{

namespace
{
// Consumed bytes are dropped from the front of the buffer once there are this many of them.
constexpr size_t COMPACT_THRESHOLD = 64 * 1024;

uint64_t LittleEndian(const uint8_t* bytes, size_t count)
{
  uint64_t value = 0;
  for (size_t i = 0; i < count; ++i)
    value |= static_cast<uint64_t>(bytes[i]) << (8 * i);
  return value;
}
} // namespace

size_t VarintLength(uint8_t first)
{
  if (first < 0x80)
    return 1;
  if (first < 0xC0)
    return 2;
  if (first < 0xE0)
    return 3;
  if (first < 0xF0)
    return 4;
  return 5;
}

uint64_t DecodeVarint(const uint8_t* bytes)
{
  const size_t length = VarintLength(bytes[0]);
  if (length == 5)
    return LittleEndian(bytes + 1, 4);
  // The first byte keeps (8 - length) low bits; the following bytes are the higher ones.
  const uint8_t lowBits = static_cast<uint8_t>(8 - length);
  const uint64_t low = bytes[0] & ((1u << lowBits) - 1);
  return low | LittleEndian(bytes + 1, length - 1) << lowBits;
}

void PartParser::Feed(const uint8_t* data, size_t size)
{
  DropConsumed();
  m_buffer.insert(m_buffer.end(), data, data + size);
}

bool PartParser::Next(Part& part)
{
  size_t pos = m_pos;
  uint64_t type;
  uint64_t size;
  if (!ReadVarint(pos, type) || !ReadVarint(pos, size) || size > m_buffer.size() - pos)
    return false;
  part.type = static_cast<uint32_t>(type);
  part.payload.assign(m_buffer.begin() + pos, m_buffer.begin() + pos + size);
  m_pos = pos + static_cast<size_t>(size);
  return true;
}

bool PartParser::ReadVarint(size_t& pos, uint64_t& value) const
{
  if (pos >= m_buffer.size())
    return false;
  const size_t length = VarintLength(m_buffer[pos]);
  if (m_buffer.size() - pos < length)
    return false;
  value = DecodeVarint(&m_buffer[pos]);
  pos += length;
  return true;
}

void PartParser::DropConsumed()
{
  if (m_pos < COMPACT_THRESHOLD && m_pos < m_buffer.size())
    return;
  m_buffer.erase(m_buffer.begin(), m_buffer.begin() + m_pos);
  m_pos = 0;
}

} // namespace sabr::ump
