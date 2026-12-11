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
 * \brief The `n` value of a YouTube stream address: its query's `n=` (as in a SABR address), else a
 *        `/n/<value>/` path segment (as in an HLS manifest address); empty when it has neither.
 */
std::string NOf(std::string_view url);

/*! \brief The address with its `n` value (see NOf) replaced by `value`; unchanged when it has none. */
std::string WithN(std::string_view url, std::string_view value);

} // namespace sabr::util
