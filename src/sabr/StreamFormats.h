/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include "FormatState.h"

#include <optional>
#include <vector>

namespace sabr
{

/*!
 * \brief One stream's formats (audio or video): the one playing, and while switching, the one being
 *        switched away from.
 *
 * A switch goes on from where the old format is held to: until the new format's first media segment
 * arrives, requests report what is held of the old one, list it as initialized, and ask from its held
 * end, so the new format's segments follow on without overlap.
 */
class StreamFormats
{
public:
  explicit StreamFormats(const FormatId& id) : m_current(id) {}

  FormatState& Current() { return m_current; }
  const FormatState& Current() const { return m_current; }

  /*!
   * \brief Switches to another format from where this stream is held to (or `playerTimeMs`). Switching
   *        to the format being switched away from takes it back as it was, ending the switch.
   */
  void SwitchTo(const FormatId& format, int64_t playerTimeMs);

  /*! \brief Plays another format with nothing carried over, for a switch a seek follows. */
  void Replace(const FormatId& format);

  /*! \brief The current format's first media segment arrived: the old format is forgotten. */
  void EndSwitch() { m_retiring.reset(); }

  /*! \brief Forgets what is held, for a seek. */
  void ClearBuffered();

  /*! \brief Whether a switch is waiting for the new format's first media segment. */
  bool Switching() const { return m_retiring && !m_current.HasBuffered(); }

  /*! \brief Where the switch began: the old format's held end. Only meaningful when Switching(). */
  int64_t SwitchStartMs() const { return m_switchStartMs; }

  /*! \brief Whether anything is held, of the current format or, during a switch, the old one. */
  bool Held() const;

  /*! \brief Where the stream is held to. Only meaningful when Held(). */
  int64_t HeldEndMs() const;

  /*! \brief Whether a time lies in what is held, of the current format or the old one. */
  bool Holds(int64_t timeMs) const;

  /*! \brief Adds what the request reports as held: the current format's run and the old one's. */
  void AddBufferedRanges(std::vector<BufferedRange>& ranges) const;

  /*! \brief Adds the formats whose init segments arrived, the old one included (a live stream's have
   *         none: each segment carries its own). */
  void AddInitializedFormats(std::vector<FormatId>& formats) const;

private:
  FormatState m_current;
  std::optional<FormatState> m_retiring;
  int64_t m_switchStartMs = 0;
};

} // namespace sabr
