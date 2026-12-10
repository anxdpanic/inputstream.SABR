/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "Mp4Builder.h"
#include "mp4/InitSegment.h"

#include <gtest/gtest.h>

using namespace sabr::mp4;
using namespace mp4test;

namespace
{

Bytes Tkhd(uint32_t trackId)
{
  return MakeFullBox("tkhd", 0, 7, Cat({U32(0), U32(0), U32(trackId), Zeros(68)}));
}

Bytes Mdhd(uint32_t timescale)
{
  return MakeFullBox("mdhd", 0, 0, Cat({U32(0), U32(0), U32(timescale), U32(0), Zeros(4)}));
}

Bytes Hdlr(const std::string& handler)
{
  return MakeFullBox("hdlr", 0, 0, Cat({U32(0), Bytes(handler.begin(), handler.end()), Zeros(13)}));
}

Bytes VisualEntry(const std::string& type, uint16_t width, uint16_t height, const Bytes& children)
{
  return MakeBox(type, Cat({Zeros(24), U16(width), U16(height), Zeros(50), children}));
}

Bytes AudioEntry(const std::string& type, uint16_t channels, uint32_t rate, const Bytes& children)
{
  return MakeBox(type,
                 Cat({Zeros(16), U16(channels), U16(16), Zeros(4), U32(rate << 16), children}));
}

Bytes Esds(const Bytes& audioSpecificConfig)
{
  const Bytes decoderSpecific =
      Cat({{0x05, static_cast<uint8_t>(audioSpecificConfig.size())}, audioSpecificConfig});
  const Bytes decoderConfig =
      Cat({{0x04, static_cast<uint8_t>(13 + decoderSpecific.size()), 0x40, 0x15},
           Zeros(11),
           decoderSpecific});
  // The ES descriptor's size uses the four-byte form, as encoders often write it.
  const Bytes es = Cat({{0x03, 0x80, 0x80, 0x80, static_cast<uint8_t>(3 + decoderConfig.size())},
                        U16(1),
                        {0x00},
                        decoderConfig});
  return MakeFullBox("esds", 0, 0, es);
}

Bytes Trex(uint32_t duration, uint32_t size, uint32_t flags)
{
  return MakeFullBox("trex", 0, 0, Cat({U32(1), U32(1), U32(duration), U32(size), U32(flags)}));
}

Bytes InitSegment(const std::string& handler,
                  uint32_t timescale,
                  const Bytes& sampleEntry,
                  const Bytes& mvex)
{
  const Bytes stsd = MakeFullBox("stsd", 0, 0, Cat({U32(1), sampleEntry}));
  const Bytes stbl = MakeBox("stbl", stsd);
  const Bytes minf = MakeBox("minf", stbl);
  const Bytes mdia = MakeBox("mdia", Cat({Mdhd(timescale), Hdlr(handler), minf}));
  const Bytes trak = MakeBox("trak", Cat({Tkhd(1), mdia}));
  return Cat({MakeBox("ftyp", Zeros(8)),
              MakeBox("moov", Cat({MakeBox("mvhd", Zeros(100)), trak, mvex})),
              MakeBox("sidx", Zeros(20))});
}

} // namespace

TEST(Mp4InitSegment, ReadsH264Track)
{
  const Bytes avcC{0x01, 0x64, 0x00, 0x28, 0xFF};
  const Bytes init =
      InitSegment("vide", 15360, VisualEntry("avc1", 1920, 1080, MakeBox("avcC", avcC)), {});
  TrackInfo track;
  ASSERT_TRUE(ParseInitSegment(init.data(), init.size(), track));
  EXPECT_EQ(track.type, TrackType::VIDEO);
  EXPECT_EQ(track.trackId, 1u);
  EXPECT_EQ(track.timescale, 15360u);
  EXPECT_EQ(track.codec, "h264");
  EXPECT_EQ(track.profile, 100);
  EXPECT_EQ(track.extraData, avcC);
  EXPECT_EQ(track.width, 1920u);
  EXPECT_EQ(track.height, 1080u);
}

TEST(Mp4InitSegment, ReadsAv1Track)
{
  const Bytes av1C{0x81, 0x08, 0x0C, 0x00};
  const Bytes init = InitSegment(
      "vide", 90000,
      VisualEntry("av01", 3840, 2160, Cat({MakeBox("av1C", av1C), MakeBox("pasp", Zeros(8))})), {});
  TrackInfo track;
  ASSERT_TRUE(ParseInitSegment(init.data(), init.size(), track));
  EXPECT_EQ(track.codec, "av1");
  EXPECT_EQ(track.profile, 0);
  EXPECT_EQ(track.extraData, av1C);
  EXPECT_EQ(track.width, 3840u);
}

TEST(Mp4InitSegment, ReadsAacTrack)
{
  const Bytes asc{0x12, 0x10};
  const Bytes init = InitSegment("soun", 44100, AudioEntry("mp4a", 2, 44100, Esds(asc)),
                                 MakeBox("mvex", Trex(1024, 0, 0x02000000)));
  TrackInfo track;
  ASSERT_TRUE(ParseInitSegment(init.data(), init.size(), track));
  EXPECT_EQ(track.type, TrackType::AUDIO);
  EXPECT_EQ(track.codec, "aac");
  EXPECT_EQ(track.extraData, asc);
  EXPECT_EQ(track.channels, 2u);
  EXPECT_EQ(track.sampleRate, 44100u);
  EXPECT_EQ(track.timescale, 44100u);
  EXPECT_EQ(track.defaultSampleDuration, 1024u);
  EXPECT_EQ(track.defaultSampleFlags, 0x02000000u);
}

TEST(Mp4InitSegment, ReadsEac3TrackWithoutExtraData)
{
  const Bytes init =
      InitSegment("soun", 48000, AudioEntry("ec-3", 6, 48000, MakeBox("dec3", {1})), {});
  TrackInfo track;
  ASSERT_TRUE(ParseInitSegment(init.data(), init.size(), track));
  EXPECT_EQ(track.codec, "eac3");
  EXPECT_TRUE(track.extraData.empty());
  EXPECT_EQ(track.channels, 6u);
}

TEST(Mp4InitSegment, LeavesUnknownCodecEmpty)
{
  const Bytes init =
      InitSegment("vide", 90000, VisualEntry("vp09", 1280, 720, MakeBox("vpcC", Zeros(8))), {});
  TrackInfo track;
  ASSERT_TRUE(ParseInitSegment(init.data(), init.size(), track));
  EXPECT_TRUE(track.codec.empty());
  EXPECT_EQ(track.width, 1280u);
}

TEST(Mp4InitSegment, FailsWithoutAvcC)
{
  const Bytes init = InitSegment("vide", 90000, VisualEntry("avc1", 1280, 720, {}), {});
  TrackInfo track;
  EXPECT_FALSE(ParseInitSegment(init.data(), init.size(), track));
}

TEST(Mp4InitSegment, FailsWithoutMoov)
{
  const Bytes init = MakeBox("ftyp", Zeros(8));
  TrackInfo track;
  EXPECT_FALSE(ParseInitSegment(init.data(), init.size(), track));
}

TEST(Mp4InitSegment, FailsOnZeroTimescale)
{
  const Bytes init = InitSegment("soun", 0, AudioEntry("mp4a", 2, 44100, Esds({0x12, 0x10})), {});
  TrackInfo track;
  EXPECT_FALSE(ParseInitSegment(init.data(), init.size(), track));
}
