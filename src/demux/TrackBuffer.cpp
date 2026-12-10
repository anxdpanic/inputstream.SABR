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

bool TrackBuffer::SetInitSegment(int32_t itag, const std::vector<uint8_t>& data)
{
  Format format;
  format.container = webm::IsWebm(data.data(), data.size()) ? Container::WEBM : Container::MP4;
  if (!ParseTrack(format.container, data, format.track))
    return false;
  if (HasTrack())
    ++m_generation;
  format.generation = m_generation;
  m_tracks[m_generation] = format.track;
  m_formats[itag] = format;
  return true;
}

const media::TrackInfo& TrackBuffer::Track() const
{
  return m_tracks.at(m_packets.empty() ? m_generation : m_packets.front().generation);
}

void TrackBuffer::Clear()
{
  m_packets.clear();
  m_handedOut = false;
  ForgetUnusedTracks();
}

bool TrackBuffer::AddMediaSegment(int32_t itag, const std::vector<uint8_t>& data)
{
  const auto found = m_formats.find(itag);
  std::vector<media::Sample> samples;
  if (found == m_formats.end() || !ParseSamples(found->second, data, samples))
    return false;
  if (samples.empty())
    return true;
  const Format& format = found->second;
  const int64_t fromDtsUs = ToMicroseconds(format.track, samples.front().dts);
  const int64_t toDtsUs = ToMicroseconds(format.track, samples.back().dts);
  if (IsBehindPlayback(fromDtsUs) || IsOverlappedByNewer(format.generation, fromDtsUs, toDtsUs))
    return true;
  DropOverlappedPackets(format.generation, fromDtsUs, toDtsUs);
  for (const media::Sample& sample : samples)
    Insert(MakePacket(format, sample, data));
  return true;
}

/*! Whether a segment starts at or before the last packet handed out, so Kodi has moved past it. */
bool TrackBuffer::IsBehindPlayback(int64_t fromDtsUs) const
{
  return m_handedOut && fromDtsUs <= m_lastHandedOutDtsUs;
}

/*! Whether a newer generation's packets are already queued within an older segment's span. */
bool TrackBuffer::IsOverlappedByNewer(uint32_t generation, int64_t fromDtsUs, int64_t toDtsUs) const
{
  return std::any_of(m_packets.begin(), m_packets.end(),
                     [&](const Packet& packet) {
                       return packet.generation > generation && packet.dtsUs >= fromDtsUs &&
                              packet.dtsUs <= toDtsUs;
                     });
}

/*! Drops queued packets of older generations within a newer segment's span. */
void TrackBuffer::DropOverlappedPackets(uint32_t generation, int64_t fromDtsUs, int64_t toDtsUs)
{
  m_packets.erase(std::remove_if(m_packets.begin(), m_packets.end(),
                                 [&](const Packet& packet) {
                                   return packet.generation < generation &&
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

bool TrackBuffer::ParseTrack(Container container,
                             const std::vector<uint8_t>& data,
                             media::TrackInfo& track)
{
  if (container == Container::WEBM)
    return webm::ParseInitSegment(data.data(), data.size(), track);
  return mp4::ParseInitSegment(data.data(), data.size(), track);
}

bool TrackBuffer::ParseSamples(const Format& format,
                               const std::vector<uint8_t>& data,
                               std::vector<media::Sample>& samples)
{
  if (format.container == Container::WEBM)
    return webm::ParseClusters(data.data(), data.size(), format.track, samples);
  return mp4::ParseFragments(data.data(), data.size(), format.track, samples);
}

int64_t TrackBuffer::ToMicroseconds(const media::TrackInfo& track, int64_t ticks)
{
  return ticks * MICROSECONDS / track.timescale;
}

Packet TrackBuffer::MakePacket(const Format& format,
                               const media::Sample& sample,
                               const std::vector<uint8_t>& data) const
{
  Packet packet;
  packet.stream = m_stream;
  packet.dtsUs = ToMicroseconds(format.track, sample.dts);
  packet.ptsUs = ToMicroseconds(format.track, sample.pts);
  packet.durationUs = ToMicroseconds(format.track, sample.duration);
  packet.keyframe = sample.keyframe;
  packet.generation = format.generation;
  packet.data.assign(data.begin() + sample.offset, data.begin() + sample.offset + sample.size);
  return packet;
}

} // namespace sabr::demux
