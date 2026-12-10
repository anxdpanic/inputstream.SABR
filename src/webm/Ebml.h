/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace sabr::webm
{

/*!
 * \brief Reads an EBML variable-length integer: the first byte's leading zero bits give its length
 *        (1 to 8 bytes).
 * \param keepMarker Keep the length marker bit, as element ids do; sizes and track numbers drop it.
 * \return the number of bytes read, or 0 when the bytes run out or the first byte is 0.
 */
size_t ReadVint(const uint8_t* data, size_t size, bool keepMarker, uint64_t& value);

/*!
 * \brief One EBML element: its id (marker kept, as the WebM spec writes them) and its payload.
 *
 * `truncated` says the element claims more bytes than the buffer holds, or has an unknown size; its
 * payload then runs to the end of the buffer. SABR's init segments end that way: their Segment element
 * gives the whole file's size, but only the headers up to the first Cluster are sent.
 */
struct Element
{
  uint32_t id = 0;
  const uint8_t* data = nullptr;
  size_t size = 0;
  bool truncated = false;
};

/*!
 * \brief Walks the elements in a byte range, one level deep.
 *
 * An element whose header can't be read ends the walk and sets Failed().
 */
class ElementReader
{
public:
  ElementReader(const uint8_t* data, size_t size) : m_data(data), m_size(size) {}
  explicit ElementReader(const Element& parent) : ElementReader(parent.data, parent.size) {}

  /*! \brief Reads the next element; false at the end or on a malformed header. */
  bool Next(Element& element);

  bool Failed() const { return m_failed; }

private:
  const uint8_t* m_data;
  size_t m_size;
  size_t m_pos = 0;
  bool m_failed = false;
};

/*! \brief Finds the first child element with an id; false when there is none. */
bool FindElement(const uint8_t* data, size_t size, uint32_t id, Element& found);

/*! \brief Finds the first child element with an id inside a parent element. */
bool FindChild(const Element& parent, uint32_t id, Element& found);

/*! \brief An unsigned integer element's value (big-endian, up to 8 bytes; 0 when empty). */
uint64_t ReadUnsigned(const Element& element);

/*! \brief A float element's value (4 or 8 bytes, IEEE 754 big-endian; 0 for other sizes). */
double ReadFloat(const Element& element);

/*! \brief A string element's value, without trailing zero padding. */
std::string ReadString(const Element& element);

/*! \brief A binary element's bytes. */
std::vector<uint8_t> ReadBinary(const Element& element);

} // namespace sabr::webm
