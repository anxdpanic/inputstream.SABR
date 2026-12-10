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
 * \brief Estimates download speed from how long replies take: an exponentially weighted average, so it
 *        follows changes within a few replies without jumping on one slow or fast one.
 *
 * Replies too small to measure (under MIN_BYTES) are left out; they are mostly request latency.
 */
class BandwidthEstimator
{
public:
  static constexpr uint64_t MIN_BYTES = 64 * 1024;

  /*! \brief Adds one reply: its size and how long it took from sending the request to its last byte. */
  void AddSample(uint64_t bytes, std::chrono::microseconds elapsed);

  /*! \brief The estimate in bytes per second; 0 before any sample. */
  uint64_t BytesPerSecond() const { return static_cast<uint64_t>(m_estimate); }

private:
  double m_estimate = 0;
  bool m_hasSample = false;
};

} // namespace sabr::player
