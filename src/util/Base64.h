/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace sabr::util
{

/*!
 * \brief Decodes base64, in either the standard or the URL-safe alphabet, with or without padding.
 *
 * YouTube hands out its ustreamer config and PO tokens URL-safe and unpadded; callers may pass either form.
 *
 * \return false on a character outside both alphabets, padding before the end, or a length no base64
 *         text can have.
 */
bool DecodeBase64(std::string_view text, std::vector<uint8_t>& out);

/*! \brief Encodes bytes as padded base64 in the standard alphabet, as Kodi's curl expects post data. */
std::string EncodeBase64(const std::vector<uint8_t>& data);

} // namespace sabr::util
