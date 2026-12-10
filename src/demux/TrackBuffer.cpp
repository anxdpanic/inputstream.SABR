/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "TrackBuffer.h"

#include "mp4/Fragment.h"
#include "mp4/InitSegment.h"
#include "webm/Cluster.h"
#include "webm/InitSegment.h"

namespace sabr::demux
{

namespace
{
constexpr int64_t MICROSECONDS = 1000000;
} // namespace

bool TrackBuffer::SetInitSegment(const std::vector<uint8_t>& data)
{
  m_container = webm::IsWebm(data.data(), data.size()) ? Container::WEBM : Container::MP4;
  media::TrackInfo track;
  if (!ParseTrack(data, track))
    return false;
  if (m_hasTrack)
    ++m_generation;
  m_track = track;
  m_tracks[m_generation] = track;
  m_hasTrack = true;
  return true;
}

const media::TrackInfo& TrackBuffer::Track() const
{
  return m_packets.empty() ? m_track : m_tracks.at(m_packets.front().generation);
}

void TrackBuffer::Clear()
{
  m_packets.clear();
  ForgetUnusedTracks();
}

bool TrackBuffer::AddMediaSegment(const std::vector<uint8_t>& data)
{
  std::vector<media::Sample> samples;
  if (!m_hasTrack || !ParseSamples(data, samples))
    return false;
  if (!samples.empty())
    DropOverlappedPackets(ToMicroseconds(samples.front().dts));
  for (const media::Sample& sample : samples)
    m_packets.push_back(MakePacket(sample, data));
  return true;
}

/*! Drops queued packets of earlier generations from where the latest generation's packets start. */
void TrackBuffer::DropOverlappedPackets(int64_t fromDtsUs)
{
  while (!m_packets.empty() && m_packets.back().generation != m_generation &&
         m_packets.back().dtsUs >= fromDtsUs)
    m_packets.pop_back();
}

/*! Forgets the tracks of generations no packet is queued for, keeping the latest. */
void TrackBuffer::ForgetUnusedTracks()
{
  const uint32_t oldest = m_packets.empty() ? m_generation : m_packets.front().generation;
  m_tracks.erase(m_tracks.begin(), m_tracks.lower_bound(oldest));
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
  ForgetUnusedTracks();
  return packet;
}

bool TrackBuffer::ParseTrack(const std::vector<uint8_t>& data, media::TrackInfo& track) const
{
  if (m_container == Container::WEBM)
    return webm::ParseInitSegment(data.data(), data.size(), track);
  return mp4::ParseInitSegment(data.data(), data.size(), track);
}

bool TrackBuffer::ParseSamples(const std::vector<uint8_t>& data,
                               std::vector<media::Sample>& samples) const
{
  if (m_container == Container::WEBM)
    return webm::ParseClusters(data.data(), data.size(), m_track, samples);
  return mp4::ParseFragments(data.data(), data.size(), m_track, samples);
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
  packet.generation = m_generation;
  packet.data.assign(data.begin() + sample.offset, data.begin() + sample.offset + sample.size);
  return packet;
}

} // namespace sabr::demux
