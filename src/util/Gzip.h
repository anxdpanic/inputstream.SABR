/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include <cstdint>
#include <vector>

namespace sabr::util
{

/*!
 * \brief Inflates gzip-compressed bytes (RFC 1952) with zlib.
 * \return false when the bytes aren't a complete, valid gzip stream.
 */
bool Gunzip(const std::vector<uint8_t>& compressed, std::vector<uint8_t>& out);

} // namespace sabr::util
