/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include <kodi/addon-instance/Inputstream.h>

namespace sabr
{

/*!
 * \brief The Kodi InputStream instance that plays one SABR stream.
 *
 * Kodi creates one per playback. It is the only part of the add-on that speaks Kodi's InputStream API;
 * protocol, parsing and buffering live in the Kodi-free code under src/.
 */
class ATTR_DLL_LOCAL CInputStream : public kodi::addon::CInstanceInputStream
{
public:
  explicit CInputStream(const kodi::addon::IInstanceInfo& instance);

  /*! \brief What this InputStream can do: it demuxes the streams itself. */
  void GetCapabilities(kodi::addon::InputstreamCapabilities& capabilities) override;

  /*! \brief Starts playing the SABR address and ListItem properties Kodi passes in. */
  bool Open(const kodi::addon::InputstreamProperty& props) override;

  /*! \brief Stops playback and releases everything Open() set up. */
  void Close() override;
};

} // namespace sabr
