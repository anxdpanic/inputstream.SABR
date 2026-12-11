/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include <string>

namespace sabr
{

/*! \brief The version in a player script's address (`/s/player/<version>/`); empty when it has none. */
std::string PlayerVersion(const std::string& playerUrl);

/*!
 * \brief Which player script an address names, as a file name: its last path segment without `.js`
 *        (`tv-player-ias-tcl`, `base`), letters, digits, '-' and '_' only; empty when there is none.
 */
std::string PlayerVariant(const std::string& playerUrl);

/*!
 * \brief Prepared players (see NSolver.h) kept in a folder, so preparing, the slow step, happens once
 *        per player version.
 *
 * One file per variant, `<variant>.js`, whose first line names the version it was prepared from: a new
 * version replaces the old one's file.
 */
class PlayerCache
{
public:
  /*! \param folder An existing folder to keep the files in. */
  explicit PlayerCache(std::string folder);

  /*! \brief The prepared player for this address's version and variant; false when none is kept. */
  bool Load(const std::string& playerUrl, std::string& preprocessed) const;

  /*! \brief Keeps the prepared player for this address's version and variant; false when it can't. */
  bool Store(const std::string& playerUrl, const std::string& preprocessed) const;

private:
  std::string FileFor(const std::string& playerUrl) const;

  std::string m_folder;
};

} // namespace sabr
