/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace sabr::ump
{

/*! \brief One UMP part: its type (see PartType) and its payload. */
struct Part
{
  uint32_t type = 0;
  std::vector<uint8_t> payload;
};

/*!
 * \brief Splits a UMP byte stream into parts as it arrives.
 *
 * UMP, the body of a SABR reply, is a run of parts, each a type and a payload size in UMP's own varint
 * (the first byte's leading one bits say how many bytes follow, little-endian), then the payload. Bytes
 * are fed in whatever chunks the network gives; Next() returns each part once all of it has arrived.
 */
class PartParser
{
public:
  /*! \brief Adds bytes received from the network. */
  void Feed(const uint8_t* data, size_t size);

  /*! \brief Takes the next complete part; false while the next part hasn't fully arrived. */
  bool Next(Part& part);

  /*! \brief Bytes fed but not yet returned in a part (0 when the stream ended cleanly). */
  size_t Pending() const { return m_buffer.size() - m_pos; }

private:
  bool ReadVarint(size_t& pos, uint64_t& value) const;
  void DropConsumed();

  std::vector<uint8_t> m_buffer;
  size_t m_pos = 0;
};

/*! \brief How many bytes a UMP varint takes, from its first byte. */
size_t VarintLength(uint8_t first);

/*!
 * \brief Decodes a UMP varint of VarintLength(bytes[0]) bytes.
 * \param bytes At least VarintLength(bytes[0]) bytes.
 */
uint64_t DecodeVarint(const uint8_t* bytes);

} // namespace sabr::ump
