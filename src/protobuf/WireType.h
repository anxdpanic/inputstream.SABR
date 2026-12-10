/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include <cstdint>

namespace sabr::protobuf
{

/*! \brief Protobuf wire types: the low three bits of a field's key. */
enum WireType : uint8_t
{
  WIRE_VARINT = 0,
  WIRE_FIXED64 = 1,
  WIRE_LENGTH_DELIMITED = 2,
  WIRE_FIXED32 = 5,
};

} // namespace sabr::protobuf
