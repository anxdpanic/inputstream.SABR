/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "Demuxer.h"

namespace sabr::demux
{

Demuxer::Demuxer(const FormatId& audio, const FormatId& video)
  : m_audioFormat(audio), m_videoFormat(video)
{
}

void Demuxer::OnInitSegment(const FormatId& format, const std::vector<uint8_t>& data)
{
  std::lock_guard<std::mutex> lock(m_mutex);
  TrackBuffer* buffer = BufferFor(format);
  if (buffer && !buffer->SetInitSegment(data))
    Fail("the init segment of itag " + std::to_string(format.itag));
  m_arrived.notify_all();
}

void Demuxer::OnMediaSegment(const FormatId& format,
                             const MediaHeader& header,
                             const std::vector<uint8_t>& data)
{
  std::lock_guard<std::mutex> lock(m_mutex);
  TrackBuffer* buffer = BufferFor(format);
  if (buffer && !buffer->AddMediaSegment(data))
    Fail("segment " + std::to_string(header.sequenceNumber) + " of itag " +
         std::to_string(format.itag));
  m_arrived.notify_all();
}

bool Demuxer::HasTracks() const
{
  std::lock_guard<std::mutex> lock(m_mutex);
  return m_audio.HasTrack() && m_video.HasTrack();
}

bool Demuxer::Track(StreamId stream, media::TrackInfo& track) const
{
  std::lock_guard<std::mutex> lock(m_mutex);
  const TrackBuffer& buffer = stream == STREAM_AUDIO ? m_audio : m_video;
  if (!buffer.HasTrack())
    return false;
  track = buffer.Track();
  return true;
}

ReadResult Demuxer::WaitForPacket(Packet& packet, std::chrono::milliseconds timeout)
{
  std::unique_lock<std::mutex> lock(m_mutex);
  bool took = false;
  const bool ready =
      m_arrived.wait_for(lock, timeout,
                         [&]
                         {
                           took = TakeNext(packet);
                           return took || (m_ended && m_audio.Empty() && m_video.Empty());
                         });
  if (!ready)
    return ReadResult::WAITING;
  return took ? ReadResult::PACKET : ReadResult::ENDED;
}

void Demuxer::SetEnded()
{
  std::lock_guard<std::mutex> lock(m_mutex);
  m_ended = true;
  m_arrived.notify_all();
}

void Demuxer::Clear()
{
  std::lock_guard<std::mutex> lock(m_mutex);
  m_audio.Clear();
  m_video.Clear();
  m_ended = false;
}

bool Demuxer::Failed() const
{
  std::lock_guard<std::mutex> lock(m_mutex);
  return m_error.IsSet();
}

sabr::Error Demuxer::Error() const
{
  std::lock_guard<std::mutex> lock(m_mutex);
  return m_error;
}

TrackBuffer* Demuxer::BufferFor(const FormatId& format)
{
  if (format.itag == m_audioFormat.itag)
    return &m_audio;
  if (format.itag == m_videoFormat.itag)
    return &m_video;
  return nullptr;
}

/*! The earlier of the two streams' next packets, once the other stream has one queued or has ended. */
bool Demuxer::TakeNext(Packet& packet)
{
  const bool audioWaiting = m_audio.Empty() && !m_ended;
  const bool videoWaiting = m_video.Empty() && !m_ended;
  if (audioWaiting || videoWaiting || (m_audio.Empty() && m_video.Empty()))
    return false;
  const bool takeAudio =
      m_video.Empty() || (!m_audio.Empty() && m_audio.NextDtsUs() <= m_video.NextDtsUs());
  packet = takeAudio ? m_audio.Pop() : m_video.Pop();
  return true;
}

void Demuxer::Fail(const std::string& segment)
{
  if (!m_error.IsSet())
    m_error = sabr::Error{ErrorKind::UNREADABLE_SEGMENT, segment};
}

} // namespace sabr::demux
