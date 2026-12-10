/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "Ebml.h"

#include <cstring>

namespace sabr::webm
{

namespace
{

constexpr size_t MAX_VINT_LENGTH = 8;

/*! A vint's length from its first byte; 0 when the byte is 0 (a length over 8). */
size_t VintLength(uint8_t first)
{
  for (size_t length = 1; length <= MAX_VINT_LENGTH; ++length)
  {
    if (first & (0x80 >> (length - 1)))
      return length;
  }
  return 0;
}

/*! Whether a size vint's value bits are all ones: EBML's "unknown size". */
bool IsUnknownSize(uint64_t value, size_t length)
{
  return value == (uint64_t{1} << (7 * length)) - 1;
}

uint64_t BigEndian(const uint8_t* data, size_t size)
{
  uint64_t value = 0;
  for (size_t i = 0; i < size; ++i)
    value = value << 8 | data[i];
  return value;
}

} // namespace

size_t ReadVint(const uint8_t* data, size_t size, bool keepMarker, uint64_t& value)
{
  if (size == 0)
    return 0;
  const size_t length = VintLength(data[0]);
  if (length == 0 || length > size)
    return 0;
  const uint8_t first = keepMarker ? data[0] : data[0] & ((0x80 >> (length - 1)) - 1);
  value = first;
  for (size_t i = 1; i < length; ++i)
    value = value << 8 | data[i];
  return length;
}

bool ElementReader::Next(Element& element)
{
  if (m_failed || m_pos >= m_size)
    return false;
  uint64_t id;
  uint64_t size;
  const size_t idLength = ReadVint(m_data + m_pos, m_size - m_pos, true, id);
  const size_t sizeLength =
      idLength ? ReadVint(m_data + m_pos + idLength, m_size - m_pos - idLength, false, size) : 0;
  if (idLength == 0 || idLength > 4 || sizeLength == 0)
  {
    m_failed = true;
    return false;
  }
  m_pos += idLength + sizeLength;
  const size_t remaining = m_size - m_pos;
  element.id = static_cast<uint32_t>(id);
  element.data = m_data + m_pos;
  element.truncated = IsUnknownSize(size, sizeLength) || size > remaining;
  element.size = element.truncated ? remaining : static_cast<size_t>(size);
  m_pos += element.size;
  return true;
}

bool FindElement(const uint8_t* data, size_t size, uint32_t id, Element& found)
{
  ElementReader reader(data, size);
  Element element;
  while (reader.Next(element))
  {
    if (element.id == id)
    {
      found = element;
      return true;
    }
  }
  return false;
}

bool FindChild(const Element& parent, uint32_t id, Element& found)
{
  return FindElement(parent.data, parent.size, id, found);
}

uint64_t ReadUnsigned(const Element& element)
{
  return element.size <= 8 ? BigEndian(element.data, element.size) : 0;
}

double ReadFloat(const Element& element)
{
  const uint64_t bits = BigEndian(element.data, element.size <= 8 ? element.size : 0);
  if (element.size == 4)
  {
    const uint32_t narrow = static_cast<uint32_t>(bits);
    float value;
    std::memcpy(&value, &narrow, sizeof(value));
    return value;
  }
  if (element.size == 8)
  {
    double value;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
  }
  return 0;
}

std::string ReadString(const Element& element)
{
  std::string text(reinterpret_cast<const char*>(element.data), element.size);
  const size_t end = text.find('\0');
  return end == std::string::npos ? text : text.substr(0, end);
}

std::vector<uint8_t> ReadBinary(const Element& element)
{
  return std::vector<uint8_t>(element.data, element.data + element.size);
}

} // namespace sabr::webm
