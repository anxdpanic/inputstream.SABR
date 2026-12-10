/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include "Packet.h"
#include "media/Track.h"

#include <cstdint>
#include <deque>
#include <vector>

namespace sabr::demux
{

/*!
 * \brief One stream's track description and the packets waiting for Kodi.
 *
 * The init segment decides the container: WebM when it starts with an EBML header, fragmented MP4
 * otherwise; the stream's media segments are read the same way. Holds no lock: the Demuxer that owns
 * it does.
 */
class TrackBuffer
{
public:
  explicit TrackBuffer(StreamId stream) : m_stream(stream) {}

  /*! \brief Takes the track description from an init segment; false when it can't be read. */
  bool SetInitSegment(const std::vector<uint8_t>& data);

  bool HasTrack() const { return m_hasTrack; }
  const media::TrackInfo& Track() const { return m_track; }

  /*! \brief Queues a media segment's samples as packets; false when the segment can't be read. */
  bool AddMediaSegment(const std::vector<uint8_t>& data);

  bool Empty() const { return m_packets.empty(); }

  /*! \brief The next packet's decode time; only meaningful when not Empty(). */
  int64_t NextDtsUs() const { return m_packets.front().dtsUs; }

  /*! \brief Where the queued packets end, in microseconds; 0 when Empty(). */
  int64_t EndUs() const;

  /*! \brief Removes and returns the next packet. Only call when not Empty(). */
  Packet Pop();

  /*! \brief Drops the queued packets, after a seek. The track description stays. */
  void Clear() { m_packets.clear(); }

private:
  enum class Container
  {
    MP4,
    WEBM,
  };

  bool ParseTrack(const std::vector<uint8_t>& data, media::TrackInfo& track) const;
  bool ParseSamples(const std::vector<uint8_t>& data, std::vector<media::Sample>& samples) const;
  int64_t ToMicroseconds(int64_t ticks) const;
  Packet MakePacket(const media::Sample& sample, const std::vector<uint8_t>& data) const;

  StreamId m_stream;
  Container m_container = Container::MP4;
  bool m_hasTrack = false;
  media::TrackInfo m_track;
  std::deque<Packet> m_packets;
};

} // namespace sabr::demux
