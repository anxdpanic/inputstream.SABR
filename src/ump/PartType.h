/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include <cstdint>

namespace sabr::ump
{

/*!
 * \brief The UMP part types a SABR reply carries that this add-on acts on.
 *
 * Other types turn up too (onesie, snackbar messages and more); they are skipped.
 */
enum PartType : uint32_t
{
  PART_MEDIA_HEADER = 20,
  PART_MEDIA = 21,
  PART_MEDIA_END = 22,
  PART_LIVE_METADATA = 31,
  PART_NEXT_REQUEST_POLICY = 35,
  PART_FORMAT_INITIALIZATION_METADATA = 42,
  PART_SABR_REDIRECT = 43,
  PART_SABR_ERROR = 44,
  PART_SABR_SEEK = 45,
  PART_RELOAD_PLAYER_RESPONSE = 46,
  PART_SABR_CONTEXT_UPDATE = 57,
  PART_STREAM_PROTECTION_STATUS = 58,
  PART_SABR_CONTEXT_SENDING_POLICY = 59,
};

} // namespace sabr::ump
