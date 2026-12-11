/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include "Messages.h"
#include "Request.h"

#include <cstdint>

namespace sabr
{

/*!
 * \brief What the player holds of one format: its metadata, whether its init segment arrived, and the
 *        run of media segments received since playback started or last moved.
 *
 * The run is what the next request reports as a BufferedRange, so the server sends what follows it.
 */
class FormatState
{
public:
  explicit FormatState(const FormatId& id) : m_id(id) {}

  const FormatId& Id() const { return m_id; }

  /*! \brief Whether a format named by the server is this one. Itags are unique within a video. */
  bool Matches(int32_t itag) const { return m_id.itag == itag; }

  void SetMetadata(const FormatInitializationMetadata& metadata);
  bool HasMetadata() const { return m_hasMetadata; }
  int64_t EndTimeMs() const { return m_metadata.endTimeMs; }
  const std::string& MimeType() const { return m_metadata.mimeType; }

  void MarkInitialized() { m_initialized = true; }
  bool Initialized() const { return m_initialized; }

  /*!
   * \brief Records a media segment.
   * \return false when the segment is already in the run, so it should be dropped. A segment that
   *         doesn't follow the run starts a new one.
   */
  bool AddSegment(const MediaHeader& header);

  /*! \brief Forgets the run, after a seek. */
  void ClearBuffered() { m_hasBuffered = false; }

  bool HasBuffered() const { return m_hasBuffered; }

  /*! \brief The run as the request reports it. Only meaningful when HasBuffered(). */
  BufferedRange Buffered() const { return m_buffered; }

  /*! \brief The run's last segment number. Only meaningful when HasBuffered(). */
  int32_t LastSequence() const { return m_buffered.endSegmentIndex; }

  /*! \brief Where the run ends, in milliseconds. Only meaningful when HasBuffered(). */
  int64_t BufferedEndMs() const { return m_buffered.startTimeMs + m_buffered.durationMs; }

  /*! \brief Whether the run reaches the format's last segment. */
  bool Finished() const;

  /*! \brief Whether a media segment is in the run held. */
  bool Holds(int32_t sequenceNumber) const;

  /*!
   * \brief A segment's duration: its header's, or for a header without one (a live stream's), the one
   *        learned from consecutive segments' starts; 0 before there is one.
   */
  int64_t DurationOf(const MediaHeader& header) const;

private:
  bool Follows(int32_t sequenceNumber) const;
  void LearnDuration(const MediaHeader& header);
  void StartRun(const MediaHeader& header);
  void ExtendRun(const MediaHeader& header);

  FormatId m_id;
  FormatInitializationMetadata m_metadata;
  bool m_hasMetadata = false;
  bool m_initialized = false;
  bool m_hasBuffered = false;
  BufferedRange m_buffered;
  /*! The latest segment's start, and the duration learned from consecutive starts. */
  int64_t m_lastStartMs = 0;
  int64_t m_learnedDurationMs = 0;
};

} // namespace sabr
