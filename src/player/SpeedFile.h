/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include <cstdint>
#include <string>
#include <utility>

namespace sabr::player
{

/*!
 * \brief The bandwidth the last playback measured, kept in a small file, so the next one can start at a
 *        quality the connection carries (ChooseStart) instead of working up to it.
 */
class SpeedFile
{
public:
  explicit SpeedFile(std::string path) : m_path(std::move(path)) {}

  /*! \brief The kept speed, bytes per second; 0 when there is none or the file can't be read. */
  uint64_t Load() const;

  /*! \brief Keeps a speed, bytes per second; false when it can't be written. */
  bool Store(uint64_t bytesPerSecond) const;

  /*! \brief Forgets the kept speed. */
  void Forget() const;

private:
  std::string m_path;
};

} // namespace sabr::player
