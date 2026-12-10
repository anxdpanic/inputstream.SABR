/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "Boxes.h"

namespace sabr::mp4
{

namespace
{
constexpr size_t BOX_HEADER_SIZE = 8;
constexpr size_t LARGE_SIZE_FIELD = 8;
} // namespace

void ByteReader::Skip(size_t count)
{
  if (m_failed || Remaining() < count)
  {
    m_failed = true;
    return;
  }
  m_pos += count;
}

uint64_t ByteReader::Read(size_t width)
{
  if (m_failed || Remaining() < width)
  {
    m_failed = true;
    return 0;
  }
  uint64_t value = 0;
  for (size_t i = 0; i < width; ++i)
    value = value << 8 | m_data[m_pos + i];
  m_pos += width;
  return value;
}

bool BoxReader::Next(Box& box)
{
  if (m_failed || m_reader.Remaining() == 0)
    return false;
  box.start = m_reader.Current();
  const size_t available = m_reader.Remaining();
  uint64_t size = m_reader.U32();
  box.type = m_reader.U32();
  size_t header = BOX_HEADER_SIZE;
  if (size == 1)
  {
    size = m_reader.U64();
    header += LARGE_SIZE_FIELD;
  }
  else if (size == 0)
  {
    size = available;
  }
  if (m_reader.Failed() || size < header || size > available)
  {
    m_failed = true;
    return false;
  }
  box.data = box.start + header;
  box.size = static_cast<size_t>(size) - header;
  m_reader.Skip(box.size);
  return true;
}

bool FindBox(const uint8_t* data, size_t size, uint32_t type, Box& found)
{
  BoxReader reader(data, size);
  Box box;
  while (reader.Next(box))
  {
    if (box.type == type)
    {
      found = box;
      return true;
    }
  }
  return false;
}

bool FindChild(const Box& parent, uint32_t type, Box& found)
{
  return FindBox(parent.data, parent.size, type, found);
}

} // namespace sabr::mp4
