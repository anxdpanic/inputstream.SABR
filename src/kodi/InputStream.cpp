/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "InputStream.h"

namespace sabr
{

CInputStream::CInputStream(const kodi::addon::IInstanceInfo& instance)
  : kodi::addon::CInstanceInputStream(instance)
{
}

void CInputStream::GetCapabilities(kodi::addon::InputstreamCapabilities& capabilities)
{
  capabilities.SetMask(INPUTSTREAM_SUPPORTS_IDEMUX);
}

bool CInputStream::Open(const kodi::addon::InputstreamProperty& props)
{
  kodi::Log(ADDON_LOG_INFO, "inputstream.sabr: playback isn't implemented yet");
  return false;
}

void CInputStream::Close()
{
}

} // namespace sabr
