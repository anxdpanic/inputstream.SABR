/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include "Boxes.h"
#include "media/Track.h"

namespace sabr::mp4
{

/*!
 * \brief Reads a visual sample entry's colour boxes into `colour`: colr (nclx: primaries, transfer,
 *        matrix and range), mdcv (the mastering display) and clli (content light levels).
 *
 * \param children The sample entry's child boxes. Boxes that are missing or malformed leave their part
 *        of `colour` as it is.
 */
void ReadColour(const Box& children, media::Colour& colour);

} // namespace sabr::mp4
