/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace sabr::net
{

/*! \brief The body of an HTTP response, read as it arrives. */
class ResponseStream
{
public:
  virtual ~ResponseStream() = default;

  /*!
   * \brief Reads up to `size` bytes.
   * \return the number of bytes read, 0 at the end of the body, or -1 on a network error.
   */
  virtual int Read(uint8_t* buffer, size_t size) = 0;
};

/*!
 * \brief Sends HTTP requests: SABR requests, and reloads. The add-on's implementation goes through Kodi's network stack; the tests
 *        use a scripted one.
 */
class Transport
{
public:
  virtual ~Transport() = default;

  /*!
   * \brief POSTs a protobuf body to a URL.
   * \return the response body, or nullptr when the request failed (no connection, or an HTTP error).
   */
  virtual std::unique_ptr<ResponseStream> Post(const std::string& url,
                                               const std::vector<uint8_t>& body) = 0;

  /*!
   * \brief GETs a URL, for the calling add-on's reload address.
   * \return the response body, or nullptr when the request failed (no connection, or an HTTP error).
   */
  virtual std::unique_ptr<ResponseStream> Get(const std::string& url) = 0;
};

} // namespace sabr::net
