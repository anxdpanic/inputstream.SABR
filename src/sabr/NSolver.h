/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include <string>

/*!
 * \file
 * Solving YouTube's `n` challenge with yt-dlp-ejs (resources/ejs, see tools/update-ejs.py) on QuickJS.
 *
 * Web and TV clients' stream addresses carry `n`; googlevideo refuses them (HTTP 403) until it is replaced by
 * the answer the player script that issued the address computes from it. The solver extracts that computation
 * from the player script. Parsing a player (about 2.5 MB) is the slow step, about 40 s on a Vero V, so it is
 * done once per player version (PreparePlayer) and its output kept; each answer then takes a second or two.
 */

namespace sabr
{

/*! \brief yt-dlp-ejs's two scripts, as the add-on ships them. */
struct SolverScripts
{
  std::string lib;
  std::string core;
};

/*!
 * \brief Prepares a player script for solving: the slow step.
 * \param player The player script's text.
 * \param preprocessed Set to the solver's preprocessed form of it, to keep and pass to SolveN().
 * \return false, with `error` set, when the solver can't run or finds no `n` computation in the player.
 */
bool PreparePlayer(const SolverScripts& scripts,
                   const std::string& player,
                   std::string& preprocessed,
                   std::string& error);

/*!
 * \brief Solves one `n` challenge against a prepared player.
 * \return false, with `error` set, when the solver can't run or the computation fails.
 */
bool SolveN(const SolverScripts& scripts,
            const std::string& preprocessed,
            const std::string& challenge,
            std::string& answer,
            std::string& error);

} // namespace sabr
