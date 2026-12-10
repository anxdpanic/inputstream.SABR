/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include "Packet.h"
#include "TrackBuffer.h"
#include "sabr/Error.h"
#include "sabr/SegmentSink.h"

#include <chrono>
#include <condition_variable>
#include <mutex>
#include <string>

namespace sabr::demux
{

/*! \brief What WaitForPacket found. */
enum class ReadResult
{
  PACKET,
  WAITING,
  ENDED,
};

/*!
 * \brief Turns the session's segments into one stream of packets for Kodi.
 *
 * The download thread delivers segments (as the Session's SegmentSink); Kodi's demux thread takes
 * packets in decode order across audio and video. A packet is only handed out once the other stream
 * has a later one queued too, or has ended, so the two stay interleaved.
 */
class Demuxer : public SegmentSink
{
public:
  Demuxer(const FormatId& audio, const FormatId& video);

  void OnInitSegment(const FormatId& format, const std::vector<uint8_t>& data) override;
  void OnMediaSegment(const FormatId& format,
                      const MediaHeader& header,
                      const std::vector<uint8_t>& data) override;

  /*! \brief Whether both streams' track descriptions have arrived. */
  bool HasTracks() const;

  /*! \brief A stream's track description; false before its init segment arrived. */
  bool Track(StreamId stream, media::TrackInfo& track) const;

  /*!
   * \brief Takes the next packet in decode order, waiting up to `timeout` for one.
   * \return PACKET with `packet` set; WAITING when none arrived in time; ENDED when everything was
   *         delivered and taken.
   */
  ReadResult WaitForPacket(Packet& packet, std::chrono::milliseconds timeout);

  /*! \brief Says no more segments will come, so the last packets go out without a partner. */
  void SetEnded();

  /*! \brief Drops queued packets and the end mark, after a seek. Track descriptions stay. */
  void Clear();

  /*! \brief Whether a segment couldn't be read; Error() says which. */
  bool Failed() const;
  sabr::Error Error() const;

private:
  TrackBuffer* BufferFor(const FormatId& format);
  bool TakeNext(Packet& packet);
  void Fail(const std::string& segment);

  FormatId m_audioFormat;
  FormatId m_videoFormat;
  TrackBuffer m_audio{STREAM_AUDIO};
  TrackBuffer m_video{STREAM_VIDEO};
  bool m_ended = false;
  sabr::Error m_error;
  mutable std::mutex m_mutex;
  std::condition_variable m_arrived;
};

} // namespace sabr::demux
