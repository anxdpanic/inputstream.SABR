/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "SpeedFile.h"

#include <cstdio>
#include <fstream>

namespace sabr::player
{

namespace
{
// More than any connection's (80 Gbit/s): a damaged file's number isn't taken for a speed.
constexpr uint64_t MOST_BYTES_PER_SECOND = 10000000000ULL;
} // namespace

uint64_t SpeedFile::Load() const
{
  std::ifstream in(m_path);
  uint64_t bytesPerSecond = 0;
  if (!(in >> bytesPerSecond) || bytesPerSecond > MOST_BYTES_PER_SECOND)
    return 0;
  return bytesPerSecond;
}

bool SpeedFile::Store(uint64_t bytesPerSecond) const
{
  std::ofstream out(m_path, std::ios::trunc);
  out << bytesPerSecond << '\n';
  out.close();
  return !out.fail();
}

void SpeedFile::Forget() const
{
  std::remove(m_path.c_str());
}

} // namespace sabr::player
