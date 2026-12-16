/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include <chrono>
#include <cstdint>

namespace sabr::player
{

/*!
 * \brief Guesses where playback is from the clock, so Kodi is not handed media far ahead of it.
 *
 * Kodi says neither where it is playing nor how much it holds, and a player may keep taking packets
 * long after its own queues should be full (Kodi on CoreELEC took eight minutes of video in half a
 * minute). Taken packets are what the download goes by, so without a limit everything ahead is
 * fetched at the quality of the moment, and a later quality switch is only seen once it has all
 * played. The guess starts at the first packet Kodi takes after opening or seeking and moves with
 * Kodi's play speed; it runs ahead while Kodi fills its buffer before the picture starts, which only
 * lets Kodi take a little more.
 */
class PlaybackClock
{
public:
  using Clock = std::chrono::steady_clock;

  /*! \brief How far past the guess Kodi may take media. */
  static constexpr int64_t MAX_AHEAD_MS = 10000;

  /*! \brief Forgets the guess: after a seek, it starts again at the next packet taken. */
  void Reset();

  /*! \brief A packet at `ptsMs` was handed to Kodi; the first one after a reset starts the guess. */
  void Handed(int64_t ptsMs, Clock::time_point now);

  /*! \brief Kodi's play speed, as Kodi gives it: 1000 is normal, 0 paused. */
  void SetSpeed(int speed, Clock::time_point now);

  /*! \brief Whether a packet at `ptsMs` may be handed to Kodi now. */
  bool MayHand(int64_t ptsMs, Clock::time_point now) const;

  /*! \brief The guessed playback position, in milliseconds; only meaningful once started. */
  int64_t PositionMs(Clock::time_point now) const;

private:
  static constexpr int NORMAL_SPEED = 1000;

  bool m_started = false;
  int64_t m_anchorMs = 0;
  Clock::time_point m_anchorTime;
  int m_speed = NORMAL_SPEED;
};

} // namespace sabr::player
