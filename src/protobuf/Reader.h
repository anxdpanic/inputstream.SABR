/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include "WireType.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace sabr::protobuf
{

class Reader;

/*!
 * \brief One field read from a protobuf message.
 *
 * Varint and fixed-width fields carry their value in `value`. Length-delimited fields point into the
 * message being read (`data`, `size`), so a Field is only valid while that message's bytes are.
 */
struct Field
{
  uint32_t number = 0;
  WireType wireType = WIRE_VARINT;
  uint64_t value = 0;
  const uint8_t* data = nullptr;
  size_t size = 0;

  /*! \brief A length-delimited field's bytes as a string. */
  std::string String() const;

  /*! \brief A length-delimited field's bytes, copied. */
  std::vector<uint8_t> Bytes() const;

  /*! \brief A Reader over a length-delimited field holding a nested message. */
  Reader Message() const;
};

/*!
 * \brief Reads a protobuf message's fields one at a time, in wire order.
 *
 * Unknown fields are returned like any other so the caller can skip them. Malformed input (a truncated
 * varint or value, or an unsupported wire type) ends reading and sets Failed().
 */
class Reader
{
public:
  Reader(const uint8_t* data, size_t size);
  explicit Reader(const std::vector<uint8_t>& data);

  /*! \brief Reads the next field; false at the end of the message or on malformed input. */
  bool Next(Field& field);

  /*! \brief Whether reading stopped on malformed input rather than at the end. */
  bool Failed() const { return m_failed; }

private:
  bool ReadVarint(uint64_t& value);
  bool ReadFixed(size_t width, uint64_t& value);
  bool ReadLengthDelimited(Field& field);
  bool ReadValue(Field& field);
  bool Fail();

  const uint8_t* m_data;
  size_t m_size;
  size_t m_pos = 0;
  bool m_failed = false;
};

} // namespace sabr::protobuf
