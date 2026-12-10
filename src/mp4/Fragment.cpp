/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "Fragment.h"

#include "Boxes.h"

namespace sabr::mp4
{

namespace
{

// tfhd flags
constexpr uint32_t TFHD_BASE_DATA_OFFSET = 0x000001;
constexpr uint32_t TFHD_SAMPLE_DESCRIPTION_INDEX = 0x000002;
constexpr uint32_t TFHD_DEFAULT_DURATION = 0x000008;
constexpr uint32_t TFHD_DEFAULT_SIZE = 0x000010;
constexpr uint32_t TFHD_DEFAULT_FLAGS = 0x000020;

// trun flags
constexpr uint32_t TRUN_DATA_OFFSET = 0x000001;
constexpr uint32_t TRUN_FIRST_SAMPLE_FLAGS = 0x000004;
constexpr uint32_t TRUN_DURATION = 0x000100;
constexpr uint32_t TRUN_SIZE = 0x000200;
constexpr uint32_t TRUN_FLAGS = 0x000400;
constexpr uint32_t TRUN_COMPOSITION_OFFSET = 0x000800;

// sample flags
constexpr uint32_t SAMPLE_IS_NON_SYNC = 0x00010000;

/*! The defaults and position one track fragment's samples start from. */
struct FragmentState
{
  size_t baseOffset = 0;
  int64_t decodeTime = 0;
  uint32_t defaultDuration = 0;
  uint32_t defaultSize = 0;
  uint32_t defaultFlags = 0;
};

bool ParseTfhd(const Box& tfhd, size_t moofOffset, FragmentState& state)
{
  ByteReader reader(tfhd.data, tfhd.size);
  const uint32_t flags = reader.U32() & 0xFFFFFF;
  reader.Skip(4); // track_ID
  state.baseOffset = flags & TFHD_BASE_DATA_OFFSET ? static_cast<size_t>(reader.U64()) : moofOffset;
  if (flags & TFHD_SAMPLE_DESCRIPTION_INDEX)
    reader.Skip(4);
  if (flags & TFHD_DEFAULT_DURATION)
    state.defaultDuration = reader.U32();
  if (flags & TFHD_DEFAULT_SIZE)
    state.defaultSize = reader.U32();
  if (flags & TFHD_DEFAULT_FLAGS)
    state.defaultFlags = reader.U32();
  return !reader.Failed();
}

/*! The fragment's start time; without a tfdt it starts where the caller says. */
bool ParseTfdt(const Box& traf, FragmentState& state)
{
  Box tfdt;
  if (!FindChild(traf, FourCC("tfdt"), tfdt))
    return true;
  ByteReader reader(tfdt.data, tfdt.size);
  const uint8_t version = reader.U8();
  reader.Skip(3);
  state.decodeTime = static_cast<int64_t>(version == 1 ? reader.U64() : reader.U32());
  return !reader.Failed();
}

/*! Reads one trun entry into a sample; the caller places it in time and in the buffer. */
Sample ReadTrunEntry(ByteReader& reader,
                     uint32_t flags,
                     uint8_t version,
                     const FragmentState& state)
{
  Sample sample;
  sample.duration = flags & TRUN_DURATION ? reader.U32() : state.defaultDuration;
  sample.size = flags & TRUN_SIZE ? reader.U32() : state.defaultSize;
  const uint32_t sampleFlags = flags & TRUN_FLAGS ? reader.U32() : state.defaultFlags;
  sample.keyframe = !(sampleFlags & SAMPLE_IS_NON_SYNC);
  if (flags & TRUN_COMPOSITION_OFFSET)
  {
    const uint32_t raw = reader.U32();
    sample.pts = version == 1 ? static_cast<int32_t>(raw) : static_cast<int64_t>(raw);
  }
  return sample;
}

/*! Reads a trun box's samples; dataOffset tracks where the next run's data starts. */
bool ParseTrun(const Box& trun,
               FragmentState& state,
               size_t& dataOffset,
               size_t segmentSize,
               std::vector<Sample>& samples)
{
  ByteReader reader(trun.data, trun.size);
  const uint8_t version = reader.U8();
  const uint32_t flags = reader.U24();
  const uint32_t count = reader.U32();
  if (flags & TRUN_DATA_OFFSET)
    dataOffset = state.baseOffset + static_cast<int32_t>(reader.U32());
  const bool hasFirstFlags = flags & TRUN_FIRST_SAMPLE_FLAGS;
  const uint32_t firstFlags = hasFirstFlags ? reader.U32() : 0;
  for (uint32_t i = 0; i < count && !reader.Failed(); ++i)
  {
    Sample sample = ReadTrunEntry(reader, flags, version, state);
    if (i == 0 && hasFirstFlags)
      sample.keyframe = !(firstFlags & SAMPLE_IS_NON_SYNC);
    sample.dts = state.decodeTime;
    sample.pts += state.decodeTime;
    sample.offset = dataOffset;
    if (sample.offset > segmentSize || sample.size > segmentSize - sample.offset)
      return false;
    state.decodeTime += sample.duration;
    dataOffset += sample.size;
    samples.push_back(sample);
  }
  return !reader.Failed();
}

FragmentState TrackDefaults(const TrackInfo& track)
{
  FragmentState state;
  state.defaultDuration = track.defaultSampleDuration;
  state.defaultSize = track.defaultSampleSize;
  state.defaultFlags = track.defaultSampleFlags;
  return state;
}

bool ParseTraf(const Box& traf,
               size_t moofOffset,
               size_t segmentSize,
               const TrackInfo& track,
               int64_t& nextDecodeTime,
               std::vector<Sample>& samples)
{
  FragmentState state = TrackDefaults(track);
  state.decodeTime = nextDecodeTime;
  Box tfhd;
  if (!FindChild(traf, FourCC("tfhd"), tfhd) || !ParseTfhd(tfhd, moofOffset, state) ||
      !ParseTfdt(traf, state))
    return false;
  size_t dataOffset = state.baseOffset;
  BoxReader children(traf);
  Box child;
  while (children.Next(child))
  {
    if (child.type == FourCC("trun") && !ParseTrun(child, state, dataOffset, segmentSize, samples))
      return false;
  }
  nextDecodeTime = state.decodeTime;
  return !children.Failed();
}

bool ParseMoof(const Box& moof,
               size_t moofOffset,
               size_t segmentSize,
               const TrackInfo& track,
               int64_t& nextDecodeTime,
               std::vector<Sample>& samples)
{
  BoxReader children(moof);
  Box child;
  while (children.Next(child))
  {
    if (child.type == FourCC("traf") &&
        !ParseTraf(child, moofOffset, segmentSize, track, nextDecodeTime, samples))
      return false;
  }
  return !children.Failed();
}

} // namespace

bool ParseFragments(const uint8_t* data,
                    size_t size,
                    const TrackInfo& track,
                    std::vector<Sample>& samples)
{
  BoxReader reader(data, size);
  Box box;
  int64_t nextDecodeTime = 0;
  while (reader.Next(box))
  {
    if (box.type != FourCC("moof"))
      continue;
    const size_t moofOffset = static_cast<size_t>(box.start - data);
    if (!ParseMoof(box, moofOffset, size, track, nextDecodeTime, samples))
      return false;
  }
  return !reader.Failed();
}

} // namespace sabr::mp4
