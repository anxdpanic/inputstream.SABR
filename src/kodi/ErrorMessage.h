/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include "sabr/Error.h"

#include <cstdint>
#include <string>

namespace sabr
{

/*! \brief The strings.po id of an error kind's message, or 0 for ErrorKind::NONE. */
uint32_t MessageId(ErrorKind kind);

/*!
 * \brief The message to show the viewer, in Kodi's language, with the error's detail in place of %s.
 *
 * Falls back to the English description when the string is missing.
 */
std::string LocalizedMessage(const Error& error);

} // namespace sabr
