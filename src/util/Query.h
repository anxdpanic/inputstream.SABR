/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include <map>
#include <string>
#include <string_view>

namespace sabr::util
{

/*!
 * \brief Reads `name=value&...` (a URL's query, or a form-encoded body) into a map, percent-decoding names
 *        and values. A name without '=' gets an empty value; of repeated names, the first counts.
 * \return false when a name or value isn't valid percent-encoding.
 */
bool ParseQuery(std::string_view text, std::map<std::string, std::string>& values);

/*! \brief The query of a URL: what follows the first '?', up to a '#'; empty when there is none. */
std::string_view QueryOf(std::string_view url);

} // namespace sabr::util
