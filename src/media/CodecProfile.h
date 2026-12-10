/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include <cstdint>
#include <vector>

/*!
 * \file
 * \brief A codec's profile from its configuration bytes, the same in MP4 and WebM. Each returns -1 when
 *        the bytes are too short or don't say.
 */

namespace sabr::media
{

/*! \brief profile_idc from an AVCDecoderConfigurationRecord (avcC). */
int H264Profile(const std::vector<uint8_t>& avcC);

/*! \brief seq_profile from an AV1CodecConfigurationRecord (av1C, also WebM's AV1 CodecPrivate). */
int Av1Profile(const std::vector<uint8_t>& av1C);

/*!
 * \brief The profile from WebM's VP9 CodecPrivate: a list of features, each an id byte, a length byte
 *        and a value, where id 1 is the profile.
 */
int Vp9Profile(const std::vector<uint8_t>& codecPrivate);

} // namespace sabr::media
