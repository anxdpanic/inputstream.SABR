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

#include <algorithm>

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
  m_handedOut = false;
  ForgetUnusedTracks();
}

bool TrackBuffer::AddMediaSegment(const std::vector<uint8_t>& data)
{
  std::vector<media::Sample> samples;
  if (!m_hasTrack || !ParseSamples(data, samples))
    return false;
  if (samples.empty() || IsBehindPlayback(samples))
    return true;
  DropOverlappedPackets(ToMicroseconds(samples.front().dts), ToMicroseconds(samples.back().dts));
  for (const media::Sample& sample : samples)
    Insert(MakePacket(sample, data));
  return true;
}

/*! Whether a segment starts at or before the last packet handed out, so Kodi has moved past it. */
bool TrackBuffer::IsBehindPlayback(const std::vector<media::Sample>& samples) const
{
  return m_handedOut && ToMicroseconds(samples.front().dts) <= m_lastHandedOutDtsUs;
}

/*! Drops queued packets of earlier generations within a newer segment's span. */
void TrackBuffer::DropOverlappedPackets(int64_t fromDtsUs, int64_t toDtsUs)
{
  m_packets.erase(std::remove_if(m_packets.begin(), m_packets.end(),
                                 [&](const Packet& packet)
                                 {
                                   return packet.generation != m_generation &&
                                          packet.dtsUs >= fromDtsUs && packet.dtsUs <= toDtsUs;
                                 }),
                  m_packets.end());
}

/*! Puts a packet in decode-time order, unless one is already queued at that time. */
void TrackBuffer::Insert(Packet packet)
{
  const auto position =
      std::upper_bound(m_packets.begin(), m_packets.end(), packet.dtsUs,
                       [](int64_t dtsUs, const Packet& queued) { return dtsUs < queued.dtsUs; });
  if (position != m_packets.begin() && std::prev(position)->dtsUs == packet.dtsUs)
    return;
  m_packets.insert(position, std::move(packet));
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
  m_handedOut = true;
  m_lastHandedOutDtsUs = packet.dtsUs;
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
