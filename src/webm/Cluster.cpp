/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "Cluster.h"

#include "Ebml.h"
#include "Ids.h"

namespace sabr::webm
{

namespace
{

constexpr uint8_t FLAG_KEYFRAME = 0x80;
constexpr uint8_t FLAG_LACING = 0x06;
constexpr size_t TIME_AND_FLAGS_SIZE = 3;

/*! What a block's header says, and where its frame is. */
struct Block
{
  uint64_t track = 0;
  int16_t relativeTime = 0;
  uint8_t flags = 0;
  size_t offset = 0;
  size_t size = 0;
};

/*! Reads a (Simple)Block's track number, relative time and flags; false when malformed or laced. */
bool ReadBlock(const Element& element, const uint8_t* base, Block& block)
{
  if (element.truncated)
    return false;
  const size_t trackLength = ReadVint(element.data, element.size, false, block.track);
  if (trackLength == 0 || element.size < trackLength + TIME_AND_FLAGS_SIZE)
    return false;
  const uint8_t* header = element.data + trackLength;
  block.relativeTime = static_cast<int16_t>(header[0] << 8 | header[1]);
  block.flags = header[2];
  const size_t headerSize = trackLength + TIME_AND_FLAGS_SIZE;
  block.offset = static_cast<size_t>(element.data + headerSize - base);
  block.size = element.size - headerSize;
  return !(block.flags & FLAG_LACING);
}

media::Sample ToSample(const Block& block, int64_t clusterTime, bool keyframe, uint32_t duration)
{
  media::Sample sample;
  sample.dts = clusterTime + block.relativeTime;
  sample.pts = sample.dts;
  sample.keyframe = keyframe;
  sample.duration = duration;
  sample.offset = block.offset;
  sample.size = block.size;
  return sample;
}

/*! Whether a block belongs to the track (a track id of 0 takes every block). */
bool IsTrack(const Block& block, const media::TrackInfo& track)
{
  return track.trackId == 0 || block.track == track.trackId;
}

bool AddSimpleBlock(const Element& element,
                    const uint8_t* base,
                    int64_t clusterTime,
                    const media::TrackInfo& track,
                    std::vector<media::Sample>& samples)
{
  Block block;
  if (!ReadBlock(element, base, block))
    return false;
  if (IsTrack(block, track))
    samples.push_back(ToSample(block, clusterTime, block.flags & FLAG_KEYFRAME, 0));
  return true;
}

bool AddBlockGroup(const Element& group,
                   const uint8_t* base,
                   int64_t clusterTime,
                   const media::TrackInfo& track,
                   std::vector<media::Sample>& samples)
{
  Element element, duration, reference;
  Block block;
  if (!FindChild(group, ID_BLOCK, element) || !ReadBlock(element, base, block))
    return false;
  if (!IsTrack(block, track))
    return true;
  const bool keyframe = !FindChild(group, ID_REFERENCE_BLOCK, reference);
  const uint32_t ticks = FindChild(group, ID_BLOCK_DURATION, duration)
                             ? static_cast<uint32_t>(ReadUnsigned(duration))
                             : 0;
  samples.push_back(ToSample(block, clusterTime, keyframe, ticks));
  return true;
}

/*!
 * Reads a cluster's blocks. In a segment still arriving (`partial`), a child cut off at the end ends the
 * cluster for now; in a whole segment it makes the segment malformed.
 */
bool ParseCluster(const Element& cluster,
                  const uint8_t* base,
                  const media::TrackInfo& track,
                  bool partial,
                  std::vector<media::Sample>& samples)
{
  int64_t clusterTime = 0;
  ElementReader children(cluster);
  Element child;
  bool ok = true;
  while (ok && children.Next(child))
  {
    if (child.truncated)
      return partial;
    if (child.id == ID_TIMECODE)
      clusterTime = static_cast<int64_t>(ReadUnsigned(child));
    else if (child.id == ID_SIMPLE_BLOCK)
      ok = AddSimpleBlock(child, base, clusterTime, track, samples);
    else if (child.id == ID_BLOCK_GROUP)
      ok = AddBlockGroup(child, base, clusterTime, track, samples);
  }
  return ok && !children.Failed();
}

/*! Gives each sample without a BlockDuration the best duration available. */
void FillDurations(std::vector<media::Sample>& samples, uint32_t defaultDuration)
{
  for (size_t i = 0; i < samples.size(); ++i)
  {
    if (samples[i].duration)
      continue;
    if (i + 1 < samples.size() && samples[i + 1].pts > samples[i].pts)
      samples[i].duration = static_cast<uint32_t>(samples[i + 1].pts - samples[i].pts);
    else if (defaultDuration)
      samples[i].duration = defaultDuration;
    else if (i > 0)
      samples[i].duration = samples[i - 1].duration;
  }
}

/*!
 * Reads the clusters among elements: at the top level, as a video's media segments have them, or inside a
 * Segment, as a live stream's do (each is a whole WebM file: EBML header, then a Segment of unknown size
 * holding Info, Tracks and a Cluster of unknown size). Block offsets count from `base`.
 */
bool WalkClusters(const uint8_t* base,
                  const uint8_t* data,
                  size_t size,
                  const media::TrackInfo& track,
                  bool partial,
                  std::vector<media::Sample>& found)
{
  ElementReader reader(data, size);
  Element element;
  while (reader.Next(element))
  {
    if (element.id == ID_SEGMENT &&
        !WalkClusters(base, element.data, element.size, track, partial, found))
      return false;
    if (element.id == ID_CLUSTER && !ParseCluster(element, base, track, partial, found))
      return false;
  }
  // In a segment still arriving, an element header cut off at the end just ends the walk.
  return partial || !reader.Failed();
}

} // namespace

bool ParseClusters(const uint8_t* data,
                   size_t size,
                   const media::TrackInfo& track,
                   std::vector<media::Sample>& samples)
{
  std::vector<media::Sample> found;
  if (!WalkClusters(data, data, size, track, false, found))
    return false;
  FillDurations(found, track.defaultSampleDuration);
  samples.insert(samples.end(), found.begin(), found.end());
  return true;
}

bool ParseAvailableClusters(const uint8_t* data,
                            size_t available,
                            const media::TrackInfo& track,
                            std::vector<media::Sample>& samples)
{
  std::vector<media::Sample> found;
  if (!WalkClusters(data, data, available, track, true, found))
    return false;
  if (found.empty())
    return true;
  found.pop_back();
  FillDurations(found, track.defaultSampleDuration);
  samples.insert(samples.end(), found.begin(), found.end());
  return true;
}

} // namespace sabr::webm
