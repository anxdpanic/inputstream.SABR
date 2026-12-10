/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "Reader.h"

namespace sabr::protobuf
{

namespace
{
constexpr int MAX_VARINT_BYTES = 10;
} // namespace

std::string Field::String() const
{
  return std::string(reinterpret_cast<const char*>(data), size);
}

std::vector<uint8_t> Field::Bytes() const
{
  return std::vector<uint8_t>(data, data + size);
}

Reader Field::Message() const
{
  return Reader(data, size);
}

Reader::Reader(const uint8_t* data, size_t size) : m_data(data), m_size(size)
{
}

Reader::Reader(const std::vector<uint8_t>& data) : Reader(data.data(), data.size())
{
}

bool Reader::Next(Field& field)
{
  if (m_failed || m_pos >= m_size)
    return false;
  uint64_t key;
  if (!ReadVarint(key) || (key >> 3) == 0)
    return Fail();
  field = Field();
  field.number = static_cast<uint32_t>(key >> 3);
  field.wireType = static_cast<WireType>(key & 7);
  return ReadValue(field);
}

bool Reader::ReadValue(Field& field)
{
  switch (field.wireType)
  {
    case WIRE_VARINT:
      return ReadVarint(field.value);
    case WIRE_FIXED64:
      return ReadFixed(8, field.value);
    case WIRE_FIXED32:
      return ReadFixed(4, field.value);
    case WIRE_LENGTH_DELIMITED:
      return ReadLengthDelimited(field);
    default:
      return Fail();
  }
}

bool Reader::ReadVarint(uint64_t& value)
{
  value = 0;
  for (int i = 0; i < MAX_VARINT_BYTES && m_pos < m_size; ++i)
  {
    const uint8_t byte = m_data[m_pos++];
    value |= static_cast<uint64_t>(byte & 0x7F) << (7 * i);
    if (byte < 0x80)
      return true;
  }
  return Fail();
}

bool Reader::ReadFixed(size_t width, uint64_t& value)
{
  if (m_size - m_pos < width)
    return Fail();
  value = 0;
  for (size_t i = 0; i < width; ++i)
    value |= static_cast<uint64_t>(m_data[m_pos + i]) << (8 * i);
  m_pos += width;
  return true;
}

bool Reader::ReadLengthDelimited(Field& field)
{
  uint64_t size;
  if (!ReadVarint(size) || size > m_size - m_pos)
    return Fail();
  field.data = m_data + m_pos;
  field.size = static_cast<size_t>(size);
  m_pos += field.size;
  return true;
}

bool Reader::Fail()
{
  m_failed = true;
  return false;
}

} // namespace sabr::protobuf
