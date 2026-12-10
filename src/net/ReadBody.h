/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include "Transport.h"

#include <string>

namespace sabr::net
{

/*!
 * \brief Reads a whole response body into `out`, for small replies such as a reload's.
 * \return false on a network error, or when the body is longer than `limit` bytes.
 */
bool ReadBody(ResponseStream& response, size_t limit, std::string& out);

} // namespace sabr::net
