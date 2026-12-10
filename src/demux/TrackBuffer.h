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
#include <map>
#include <vector>

namespace sabr::demux
{

/*!
 * \brief One stream's track description and the packets waiting for Kodi.
 *
 * The init segment decides the container: WebM when it starts with an EBML header, fragmented MP4
 * otherwise; the stream's media segments are read the same way.
 *
 * Another init segment mid-stream (the format changed: another quality or audio track) starts a new
 * generation: the segments after it are read with it, and the track description Kodi is given changes
 * when the first of their packets comes up.
 *
 * Segments can arrive out of order and overlap, mostly around a format switch, so each is merged into the
 * queue by decode time: a segment starting at or before the last packet handed out is dropped whole (its
 * tail alone would start without a keyframe), queued packets of an earlier generation that a newer
 * segment covers are dropped, and packets already queued at the same time are skipped. Holds no lock:
 * the Demuxer that owns it does.
 */
class TrackBuffer
{
public:
  explicit TrackBuffer(StreamId stream) : m_stream(stream) {}

  /*! \brief Takes the track description from an init segment, starting a new generation after the
   *         first; false when it can't be read. */
  bool SetInitSegment(const std::vector<uint8_t>& data);

  bool HasTrack() const { return m_hasTrack; }
  /*! \brief The track the next packet belongs to, or the latest one when nothing is queued. */
  const media::TrackInfo& Track() const;

  /*! \brief The next packet's generation. Only call when not Empty(). */
  uint32_t NextGeneration() const { return m_packets.front().generation; }

  /*!
   * \brief Merges a media segment's samples into the queue as packets; false when the segment can't be
   *        read. A segment Kodi has already moved past is dropped, which isn't a failure.
   */
  bool AddMediaSegment(const std::vector<uint8_t>& data);

  bool Empty() const { return m_packets.empty(); }

  /*! \brief The next packet's decode time; only meaningful when not Empty(). */
  int64_t NextDtsUs() const { return m_packets.front().dtsUs; }

  /*! \brief Where the queued packets end, in microseconds; 0 when Empty(). */
  int64_t EndUs() const;

  /*! \brief Removes and returns the next packet. Only call when not Empty(). */
  Packet Pop();

  /*! \brief Drops the queued packets, after a seek. The latest track description stays. */
  void Clear();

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
  bool IsBehindPlayback(const std::vector<media::Sample>& samples) const;
  void DropOverlappedPackets(int64_t fromDtsUs, int64_t toDtsUs);
  void Insert(Packet packet);
  void ForgetUnusedTracks();

  StreamId m_stream;
  Container m_container = Container::MP4;
  bool m_hasTrack = false;
  /*! The latest track, which new media segments are read with. */
  media::TrackInfo m_track;
  uint32_t m_generation = 0;
  /*! The tracks of the generations still queued, and the latest. */
  std::map<uint32_t, media::TrackInfo> m_tracks;
  std::deque<Packet> m_packets;
  /*! The last packet handed out's decode time, while there is one since the start or a seek. */
  bool m_handedOut = false;
  int64_t m_lastHandedOutDtsUs = 0;
};

} // namespace sabr::demux
