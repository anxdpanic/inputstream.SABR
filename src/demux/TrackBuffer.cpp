/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "TrackBuffer.h"

#include "mp4/Fragment.h"

namespace sabr::demux
{

namespace
{
constexpr int64_t MICROSECONDS = 1000000;
} // namespace

bool TrackBuffer::SetInitSegment(const std::vector<uint8_t>& data)
{
  media::TrackInfo track;
  if (!mp4::ParseInitSegment(data.data(), data.size(), track))
    return false;
  m_track = track;
  m_hasTrack = true;
  return true;
}

bool TrackBuffer::AddMediaSegment(const std::vector<uint8_t>& data)
{
  std::vector<media::Sample> samples;
  if (!m_hasTrack || !mp4::ParseFragments(data.data(), data.size(), m_track, samples))
    return false;
  for (const media::Sample& sample : samples)
    m_packets.push_back(MakePacket(sample, data));
  return true;
}

int64_t TrackBuffer::EndUs() const
{
  if (m_packets.empty())
    return 0;
  const Packet& last = m_packets.back();
  return last.dtsUs + last.durationUs;
}

Packet TrackBuffer::Pop()
{
  Packet packet = std::move(m_packets.front());
  m_packets.pop_front();
  return packet;
}

int64_t TrackBuffer::ToMicroseconds(int64_t ticks) const
{
  return ticks * MICROSECONDS / m_track.timescale;
}

Packet TrackBuffer::MakePacket(const media::Sample& sample, const std::vector<uint8_t>& data) const
{
  Packet packet;
  packet.stream = m_stream;
  packet.dtsUs = ToMicroseconds(sample.dts);
  packet.ptsUs = ToMicroseconds(sample.pts);
  packet.durationUs = ToMicroseconds(sample.duration);
  packet.keyframe = sample.keyframe;
  packet.data.assign(data.begin() + sample.offset, data.begin() + sample.offset + sample.size);
  return packet;
}

} // namespace sabr::demux
