/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "Writer.h"

#include "WireType.h"

namespace sabr::protobuf
{

void Writer::Varint(uint32_t field, uint64_t value)
{
  Key(field, WIRE_VARINT);
  RawVarint(value);
}

void Writer::Bool(uint32_t field, bool value)
{
  Varint(field, value ? 1 : 0);
}

void Writer::Bytes(uint32_t field, const std::vector<uint8_t>& value)
{
  LengthDelimited(field, value.data(), value.size());
}

void Writer::String(uint32_t field, std::string_view value)
{
  LengthDelimited(field, reinterpret_cast<const uint8_t*>(value.data()), value.size());
}

void Writer::Message(uint32_t field, const Writer& message)
{
  Bytes(field, message.Data());
}

void Writer::Key(uint32_t field, uint8_t wireType)
{
  RawVarint(static_cast<uint64_t>(field) << 3 | wireType);
}

void Writer::RawVarint(uint64_t value)
{
  while (value >= 0x80)
  {
    m_data.push_back(static_cast<uint8_t>(value | 0x80));
    value >>= 7;
  }
  m_data.push_back(static_cast<uint8_t>(value));
}

void Writer::LengthDelimited(uint32_t field, const uint8_t* data, size_t size)
{
  Key(field, WIRE_LENGTH_DELIMITED);
  RawVarint(size);
  m_data.insert(m_data.end(), data, data + size);
}

} // namespace sabr::protobuf
