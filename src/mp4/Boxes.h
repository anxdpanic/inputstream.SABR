/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include <cstddef>
#include <cstdint>

namespace sabr::mp4
{

/*! \brief A four-character box type as the big-endian number MP4 stores it. */
constexpr uint32_t FourCC(const char (&name)[5])
{
  return static_cast<uint32_t>(static_cast<uint8_t>(name[0])) << 24 |
         static_cast<uint32_t>(static_cast<uint8_t>(name[1])) << 16 |
         static_cast<uint32_t>(static_cast<uint8_t>(name[2])) << 8 |
         static_cast<uint32_t>(static_cast<uint8_t>(name[3]));
}

/*!
 * \brief Reads big-endian numbers from a byte range, front to back.
 *
 * Reading past the end returns 0 and sets Failed(); later reads keep failing.
 */
class ByteReader
{
public:
  ByteReader(const uint8_t* data, size_t size) : m_data(data), m_size(size) {}

  uint8_t U8() { return static_cast<uint8_t>(Read(1)); }
  uint16_t U16() { return static_cast<uint16_t>(Read(2)); }
  uint32_t U24() { return static_cast<uint32_t>(Read(3)); }
  uint32_t U32() { return static_cast<uint32_t>(Read(4)); }
  uint64_t U64() { return Read(8); }

  /*! \brief Skips bytes; fails when fewer remain. */
  void Skip(size_t count);

  /*! \brief Where the next read starts, as a pointer into the range. */
  const uint8_t* Current() const { return m_data + m_pos; }
  size_t Position() const { return m_pos; }
  size_t Remaining() const { return m_size - m_pos; }
  bool Failed() const { return m_failed; }

private:
  uint64_t Read(size_t width);

  const uint8_t* m_data;
  size_t m_size;
  size_t m_pos = 0;
  bool m_failed = false;
};

/*!
 * \brief One box: its type, and its payload (the bytes after the size and type).
 *
 * `start` is the box's first byte (its size field), which fragment data offsets count from.
 */
struct Box
{
  uint32_t type = 0;
  const uint8_t* start = nullptr;
  const uint8_t* data = nullptr;
  size_t size = 0;
};

/*!
 * \brief Walks the boxes in a byte range, one level deep.
 *
 * Handles 64-bit sizes (size 1) and a last box running to the end (size 0). A box whose size runs past
 * the range ends the walk and sets Failed().
 */
class BoxReader
{
public:
  BoxReader(const uint8_t* data, size_t size) : m_reader(data, size) {}
  explicit BoxReader(const Box& parent) : BoxReader(parent.data, parent.size) {}

  /*! \brief Reads the next box; false at the end or on a malformed box. */
  bool Next(Box& box);

  bool Failed() const { return m_failed; }

private:
  ByteReader m_reader;
  bool m_failed = false;
};

/*! \brief Finds the first child box of a type; false when there is none. */
bool FindBox(const uint8_t* data, size_t size, uint32_t type, Box& found);

/*! \brief Finds the first child box of a type inside a parent box. */
bool FindChild(const Box& parent, uint32_t type, Box& found);

} // namespace sabr::mp4
