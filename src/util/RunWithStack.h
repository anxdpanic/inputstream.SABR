/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include <cstddef>
#include <functional>

namespace sabr::util
{

/*!
 * \brief Runs `job` on a new thread whose stack is at least `stackBytes`, and waits for it to finish.
 *
 * For work that recurses deeply (a JavaScript parser), where a platform's default thread stack (512 KB on
 * macOS, about 1 MB on Android and Windows) may be too small.
 * \return false when no such thread could be started (then `job` hasn't run).
 */
bool RunWithStack(size_t stackBytes, const std::function<void()>& job);

} // namespace sabr::util
