/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "ReadBody.h"

namespace sabr::net
{

bool ReadBody(ResponseStream& response, size_t limit, std::string& out)
{
  out.clear();
  uint8_t buffer[4096];
  int read = 0;
  while ((read = response.Read(buffer, sizeof(buffer))) > 0)
  {
    if (out.size() + static_cast<size_t>(read) > limit)
      return false;
    out.append(reinterpret_cast<const char*>(buffer), static_cast<size_t>(read));
  }
  return read == 0;
}

} // namespace sabr::net
