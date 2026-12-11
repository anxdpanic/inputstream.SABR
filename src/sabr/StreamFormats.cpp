/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "StreamFormats.h"

namespace sabr
{

void StreamFormats::SwitchTo(const FormatId& format, int64_t playerTimeMs)
{
  if (format == m_current.Id())
    return;
  if (m_retiring && format == m_retiring->Id())
  {
    // Back to the format being switched away from: it goes on as it was.
    m_current = *m_retiring;
    m_retiring.reset();
    return;
  }
  m_switchStartMs = Held() ? HeldEndMs() : playerTimeMs;
  // A live stream's formats have no init segments, so what they hold is what counts.
  if (m_current.Initialized() || m_current.HasBuffered())
    m_retiring = m_current;
  m_current = FormatState(format);
}

void StreamFormats::Replace(const FormatId& format)
{
  if (format == m_current.Id())
    return;
  m_current = FormatState(format);
  m_retiring.reset();
}

void StreamFormats::ClearBuffered()
{
  m_current.ClearBuffered();
  m_retiring.reset();
}

bool StreamFormats::Held() const
{
  return m_current.HasBuffered() || (m_retiring && m_retiring->HasBuffered());
}

int64_t StreamFormats::HeldEndMs() const
{
  return m_current.HasBuffered() ? m_current.BufferedEndMs() : m_retiring->BufferedEndMs();
}

bool StreamFormats::Holds(int64_t timeMs) const
{
  const auto contains = [timeMs](const FormatState& format)
  {
    return format.HasBuffered() && timeMs >= format.Buffered().startTimeMs &&
           timeMs <= format.BufferedEndMs();
  };
  return contains(m_current) || (m_retiring && contains(*m_retiring));
}

void StreamFormats::AddBufferedRanges(std::vector<BufferedRange>& ranges) const
{
  if (m_current.HasBuffered())
    ranges.push_back(m_current.Buffered());
  // While switching, the old format's run is reported whatever it holds.
  if (m_retiring)
    ranges.push_back(m_retiring->Buffered());
}

void StreamFormats::AddInitializedFormats(std::vector<FormatId>& formats) const
{
  if (m_current.Initialized())
    formats.push_back(m_current.Id());
  if (m_retiring && m_retiring->Initialized())
    formats.push_back(m_retiring->Id());
}

} // namespace sabr
