/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

namespace sabr::protobuf
{

/*!
 * \brief Builds one protobuf message in wire format, field by field.
 *
 * Only what SABR requests need: varints (wire type 0) and length-delimited bytes, strings and nested
 * messages (wire type 2). Fields come out in the order they are written; nothing is buffered or sorted.
 */
class Writer
{
public:
  /*! \brief Writes an integer or enum field as a varint. */
  void Varint(uint32_t field, uint64_t value);

  /*! \brief Writes a bool field (a varint of 0 or 1). */
  void Bool(uint32_t field, bool value);

  /*! \brief Writes a bytes field. */
  void Bytes(uint32_t field, const std::vector<uint8_t>& value);

  /*! \brief Writes a string field, as UTF-8 bytes. */
  void String(uint32_t field, std::string_view value);

  /*! \brief Writes a nested message field from another Writer's output. */
  void Message(uint32_t field, const Writer& message);

  /*! \brief The message written so far. */
  const std::vector<uint8_t>& Data() const { return m_data; }

private:
  void Key(uint32_t field, uint8_t wireType);
  void RawVarint(uint64_t value);
  void LengthDelimited(uint32_t field, const uint8_t* data, size_t size);

  std::vector<uint8_t> m_data;
};

} // namespace sabr::protobuf
