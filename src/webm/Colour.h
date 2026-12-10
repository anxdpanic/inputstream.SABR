/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include "Ebml.h"
#include "media/Track.h"

namespace sabr::webm
{

/*!
 * \brief Reads a Video element's Colour: matrix, primaries, transfer, range, content light levels and
 *        mastering display. Leaves `colour` as it is when there is no Colour element.
 */
void ReadColour(const Element& video, media::Colour& colour);

} // namespace sabr::webm
