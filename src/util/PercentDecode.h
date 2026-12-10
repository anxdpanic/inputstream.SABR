/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include <string>
#include <string_view>

namespace sabr::util
{

/*!
 * \brief Decodes percent-encoding (%XX, either case of hex digit), as Python's urllib.parse.quote writes
 *        it. A '+' stays a '+'.
 * \return false on a '%' not followed by two hex digits.
 */
bool PercentDecode(std::string_view text, std::string& out);

} // namespace sabr::util
