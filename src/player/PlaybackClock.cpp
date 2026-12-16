/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "PlaybackClock.h"

namespace sabr::player
{

void PlaybackClock::Reset()
{
  m_started = false;
}

void PlaybackClock::Handed(int64_t ptsMs, Clock::time_point now)
{
  if (m_started)
    return;
  m_started = true;
  m_anchorMs = ptsMs;
  m_anchorTime = now;
}

void PlaybackClock::SetSpeed(int speed, Clock::time_point now)
{
  if (m_started)
  {
    m_anchorMs = PositionMs(now);
    m_anchorTime = now;
  }
  m_speed = speed;
}

int64_t PlaybackClock::PositionMs(Clock::time_point now) const
{
  const int64_t elapsedMs =
      std::chrono::duration_cast<std::chrono::milliseconds>(now - m_anchorTime).count();
  return m_anchorMs + elapsedMs * m_speed / NORMAL_SPEED;
}

bool PlaybackClock::MayHand(int64_t ptsMs, Clock::time_point now) const
{
  return !m_started || ptsMs <= PositionMs(now) + MAX_AHEAD_MS;
}

} // namespace sabr::player
