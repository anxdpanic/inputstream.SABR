/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "InputStream.h"

#include <kodi/AddonBase.h>

namespace sabr
{

/*!
 * \brief The add-on's entry point: Kodi asks it for an InputStream instance per playback.
 */
class ATTR_DLL_LOCAL CAddon : public kodi::addon::CAddonBase
{
public:
  ADDON_STATUS CreateInstance(const kodi::addon::IInstanceInfo& instance,
                              KODI_ADDON_INSTANCE_HDL& hdl) override
  {
    if (!instance.IsType(ADDON_INSTANCE_INPUTSTREAM))
      return ADDON_STATUS_NOT_IMPLEMENTED;
    hdl = new CInputStream(instance);
    return ADDON_STATUS_OK;
  }
};

} // namespace sabr

ADDONCREATOR(sabr::CAddon)
