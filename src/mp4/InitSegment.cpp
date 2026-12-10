/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "InitSegment.h"

#include "Boxes.h"
#include "Colour.h"
#include "media/CodecProfile.h"

#include <initializer_list>

namespace sabr::mp4
{

namespace
{

constexpr size_t FULL_BOX_HEADER = 4;
constexpr size_t VISUAL_SAMPLE_ENTRY_SIZE = 78;
constexpr size_t AUDIO_SAMPLE_ENTRY_SIZE = 28;
constexpr size_t QUICKTIME_V1_AUDIO_EXTRA = 16;
constexpr size_t DECODER_CONFIG_FIXED_SIZE = 13;

constexpr uint8_t ES_DESCRIPTOR_TAG = 3;
constexpr uint8_t DECODER_CONFIG_TAG = 4;
constexpr uint8_t DECODER_SPECIFIC_INFO_TAG = 5;

/*! The children of a sample entry start after its fixed fields. */
Box ChildrenAfter(const Box& entry, size_t fixedSize)
{
  Box children = entry;
  children.data = entry.data + fixedSize;
  children.size = entry.size - fixedSize;
  return children;
}

bool CopyPayload(const Box& parent, uint32_t type, std::vector<uint8_t>& out)
{
  Box box;
  if (!FindChild(parent, type, box))
    return false;
  out.assign(box.data, box.data + box.size);
  return true;
}

bool ParseTkhd(const Box& tkhd, TrackInfo& track)
{
  ByteReader reader(tkhd.data, tkhd.size);
  const uint8_t version = reader.U8();
  reader.Skip(3);
  reader.Skip(version == 1 ? 16 : 8);
  track.trackId = reader.U32();
  return !reader.Failed();
}

bool ParseMdhd(const Box& mdhd, TrackInfo& track)
{
  ByteReader reader(mdhd.data, mdhd.size);
  const uint8_t version = reader.U8();
  reader.Skip(3);
  reader.Skip(version == 1 ? 16 : 8);
  track.timescale = reader.U32();
  return !reader.Failed() && track.timescale != 0;
}

bool ParseHdlr(const Box& hdlr, TrackInfo& track)
{
  ByteReader reader(hdlr.data, hdlr.size);
  reader.Skip(FULL_BOX_HEADER + 4);
  const uint32_t handler = reader.U32();
  if (handler == FourCC("vide"))
    track.type = TrackType::VIDEO;
  else if (handler == FourCC("soun"))
    track.type = TrackType::AUDIO;
  return !reader.Failed();
}

/*! An MPEG-4 descriptor's size: up to four bytes of seven bits each. */
uint32_t DescriptorSize(ByteReader& reader)
{
  uint32_t size = 0;
  for (int i = 0; i < 4; ++i)
  {
    const uint8_t byte = reader.U8();
    size = size << 7 | (byte & 0x7F);
    if (byte < 0x80)
      break;
  }
  return size;
}

/*! Reads a descriptor's tag and size; false when the tag isn't the one expected. */
bool EnterDescriptor(ByteReader& reader, uint8_t tag)
{
  if (reader.U8() != tag)
    return false;
  DescriptorSize(reader);
  return !reader.Failed();
}

void SkipEsDescriptorFields(ByteReader& reader)
{
  reader.Skip(2); // ES_ID
  const uint8_t flags = reader.U8();
  if (flags & 0x80)
    reader.Skip(2); // dependsOn_ES_ID
  if (flags & 0x40)
    reader.Skip(reader.U8()); // URL
  if (flags & 0x20)
    reader.Skip(2); // OCR_ES_Id
}

/*! The AudioSpecificConfig inside an esds box's descriptors. */
bool ParseEsds(const Box& esds, TrackInfo& track)
{
  ByteReader reader(esds.data, esds.size);
  reader.Skip(FULL_BOX_HEADER);
  if (!EnterDescriptor(reader, ES_DESCRIPTOR_TAG))
    return false;
  SkipEsDescriptorFields(reader);
  if (!EnterDescriptor(reader, DECODER_CONFIG_TAG))
    return false;
  reader.Skip(DECODER_CONFIG_FIXED_SIZE);
  if (reader.U8() != DECODER_SPECIFIC_INFO_TAG)
    return false;
  const uint32_t size = DescriptorSize(reader);
  if (reader.Failed() || reader.Remaining() < size)
    return false;
  track.extraData.assign(reader.Current(), reader.Current() + size);
  return true;
}

bool ParseVisualSampleEntry(const Box& entry, TrackInfo& track)
{
  ByteReader reader(entry.data, entry.size);
  reader.Skip(24);
  track.width = reader.U16();
  track.height = reader.U16();
  if (reader.Failed() || entry.size < VISUAL_SAMPLE_ENTRY_SIZE)
    return false;
  const Box children = ChildrenAfter(entry, VISUAL_SAMPLE_ENTRY_SIZE);
  ReadColour(children, track.colour);
  if (entry.type == FourCC("avc1") || entry.type == FourCC("avc3"))
  {
    track.codec = "h264";
    if (!CopyPayload(children, FourCC("avcC"), track.extraData))
      return false;
    track.profile = media::H264Profile(track.extraData);
    return true;
  }
  if (entry.type == FourCC("av01"))
  {
    track.codec = "av1";
    if (!CopyPayload(children, FourCC("av1C"), track.extraData))
      return false;
    track.profile = media::Av1Profile(track.extraData);
    return true;
  }
  return true;
}

bool ParseAudioSampleEntry(const Box& entry, TrackInfo& track)
{
  ByteReader reader(entry.data, entry.size);
  reader.Skip(8);
  const uint16_t version = reader.U16();
  reader.Skip(6);
  track.channels = reader.U16();
  track.bitsPerSample = reader.U16();
  reader.Skip(4);
  track.sampleRate = reader.U32() >> 16;
  const size_t fixedSize = AUDIO_SAMPLE_ENTRY_SIZE + (version == 1 ? QUICKTIME_V1_AUDIO_EXTRA : 0);
  if (reader.Failed() || entry.size < fixedSize)
    return false;
  const Box children = ChildrenAfter(entry, fixedSize);
  if (entry.type == FourCC("mp4a"))
  {
    Box esds;
    track.codec = "aac";
    return FindChild(children, FourCC("esds"), esds) && ParseEsds(esds, track);
  }
  if (entry.type == FourCC("ec-3"))
    track.codec = "eac3";
  return true;
}

bool ParseStsd(const Box& stsd, TrackInfo& track)
{
  if (stsd.size < FULL_BOX_HEADER + 4)
    return false;
  Box entry;
  if (!BoxReader(stsd.data + FULL_BOX_HEADER + 4, stsd.size - FULL_BOX_HEADER - 4).Next(entry))
    return false;
  if (track.type == TrackType::VIDEO)
    return ParseVisualSampleEntry(entry, track);
  if (track.type == TrackType::AUDIO)
    return ParseAudioSampleEntry(entry, track);
  return true;
}

bool FindPath(const Box& root, std::initializer_list<uint32_t> path, Box& found)
{
  Box current = root;
  for (uint32_t type : path)
  {
    if (!FindChild(current, type, current))
      return false;
  }
  found = current;
  return true;
}

bool ParseTrak(const Box& trak, TrackInfo& track)
{
  Box tkhd, mdhd, hdlr, stsd;
  return FindChild(trak, FourCC("tkhd"), tkhd) && ParseTkhd(tkhd, track) &&
         FindPath(trak, {FourCC("mdia"), FourCC("mdhd")}, mdhd) && ParseMdhd(mdhd, track) &&
         FindPath(trak, {FourCC("mdia"), FourCC("hdlr")}, hdlr) && ParseHdlr(hdlr, track) &&
         FindPath(trak, {FourCC("mdia"), FourCC("minf"), FourCC("stbl"), FourCC("stsd")}, stsd) &&
         ParseStsd(stsd, track);
}

/*! The track's defaults for fragments (trex in mvex); missing defaults stay 0. */
bool ParseTrex(const Box& moov, TrackInfo& track)
{
  Box trex;
  if (!FindPath(moov, {FourCC("mvex"), FourCC("trex")}, trex))
    return true;
  ByteReader reader(trex.data, trex.size);
  reader.Skip(FULL_BOX_HEADER + 8);
  track.defaultSampleDuration = reader.U32();
  track.defaultSampleSize = reader.U32();
  track.defaultSampleFlags = reader.U32();
  return !reader.Failed();
}

} // namespace

bool ParseInitSegment(const uint8_t* data, size_t size, TrackInfo& track)
{
  Box moov, trak;
  return FindBox(data, size, FourCC("moov"), moov) && FindChild(moov, FourCC("trak"), trak) &&
         ParseTrak(trak, track) && ParseTrex(moov, track);
}

} // namespace sabr::mp4
