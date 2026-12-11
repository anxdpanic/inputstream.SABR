/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "FormatState.h"

namespace sabr
{

void FormatState::SetMetadata(const FormatInitializationMetadata& metadata)
{
  m_metadata = metadata;
  m_hasMetadata = true;
}

bool FormatState::AddSegment(const MediaHeader& header)
{
  if (Holds(header.sequenceNumber))
    return false;
  LearnDuration(header);
  if (Follows(header.sequenceNumber))
    ExtendRun(header);
  else
    StartRun(header);
  m_lastStartMs = header.SegmentStartMs();
  return true;
}

int64_t FormatState::DurationOf(const MediaHeader& header) const
{
  const int64_t own = header.SegmentDurationMs();
  return own > 0 ? own : m_learnedDurationMs;
}

/*! A live stream's headers give no duration: the gap from the previous segment's start stands in. */
void FormatState::LearnDuration(const MediaHeader& header)
{
  const int64_t gap = header.SegmentStartMs() - m_lastStartMs;
  if (header.SegmentDurationMs() == 0 && Follows(header.sequenceNumber) && gap > 0)
    m_learnedDurationMs = gap;
}

bool FormatState::Finished() const
{
  return m_hasBuffered && m_hasMetadata && m_metadata.endSegmentNumber > 0 &&
         m_buffered.endSegmentIndex >= m_metadata.endSegmentNumber;
}

bool FormatState::Holds(int32_t sequenceNumber) const
{
  return m_hasBuffered && sequenceNumber >= m_buffered.startSegmentIndex &&
         sequenceNumber <= m_buffered.endSegmentIndex;
}

bool FormatState::Follows(int32_t sequenceNumber) const
{
  return m_hasBuffered && sequenceNumber == m_buffered.endSegmentIndex + 1;
}

void FormatState::StartRun(const MediaHeader& header)
{
  m_buffered = BufferedRange();
  m_buffered.formatId = m_id;
  m_buffered.startTimeMs = header.SegmentStartMs();
  m_buffered.durationMs = DurationOf(header);
  m_buffered.startSegmentIndex = header.sequenceNumber;
  m_buffered.endSegmentIndex = header.sequenceNumber;
  m_buffered.timeRange = header.timeRange;
  m_hasBuffered = true;
}

void FormatState::ExtendRun(const MediaHeader& header)
{
  m_buffered.durationMs = header.SegmentStartMs() + DurationOf(header) - m_buffered.startTimeMs;
  m_buffered.endSegmentIndex = header.sequenceNumber;
  if (m_buffered.timeRange.timescale == header.timeRange.timescale)
    m_buffered.timeRange.durationTicks = header.timeRange.startTicks +
                                         header.timeRange.durationTicks -
                                         m_buffered.timeRange.startTicks;
}

} // namespace sabr
