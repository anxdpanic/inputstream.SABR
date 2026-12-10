/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "webm/InitSegment.h"
#include "webm/WebmBuilder.h"

#include <gtest/gtest.h>

using namespace sabr;
using namespace webmtest;

namespace
{

const Bytes OPUS_HEAD{'O',  'p', 'u',  's',  'H', 'e', 'a', 'd', 1, 2,
                      0x38, 1,   0x80, 0xBB, 0,   0,   0,   0,   0};

/*! An init segment as SABR sends it: header, then a Segment claiming far more than is there. */
Bytes InitSegment(const Bytes& trackEntry, uint64_t timecodeScale = 1000000)
{
  const Bytes header = MakeElement(0x1A45DFA3, MakeString(0x4282, "webm"));
  const Bytes info = MakeElement(0x1549A966, MakeUnsigned(0x2AD7B1, timecodeScale));
  const Bytes tracks = MakeElement(0x1654AE6B, MakeElement(0xAE, trackEntry));
  const Bytes cues = MakeElement(0x1C53BB6B, Bytes(16, 0));
  const Bytes body = Cat({info, tracks, cues});
  return Cat({header, MakeElementClaiming(0x18538067, 971124629, body)});
}

Bytes VideoEntry(const std::string& codecId)
{
  return Cat({MakeUnsigned(0xD7, 1), MakeUnsigned(0x83, 1), MakeUnsigned(0x23E383, 16666666),
              MakeString(0x86, codecId),
              MakeElement(0xE0, Cat({MakeUnsigned(0xB0, 1920), MakeUnsigned(0xBA, 1080)}))});
}

Bytes OpusEntry()
{
  return Cat({MakeUnsigned(0xD7, 1), MakeUnsigned(0x83, 2), MakeString(0x86, "A_OPUS"),
              MakeElement(0x63A2, OPUS_HEAD),
              MakeElement(0xE1, Cat({MakeFloat(0xB5, 48000.0f), MakeUnsigned(0x9F, 2),
                                     MakeUnsigned(0x6264, 16)}))});
}

} // namespace

TEST(WebmInitSegment, ReadsAVp9Track)
{
  const Bytes init = InitSegment(VideoEntry("V_VP9"));
  media::TrackInfo track;
  ASSERT_TRUE(webm::ParseInitSegment(init.data(), init.size(), track));
  EXPECT_EQ(track.type, media::TrackType::VIDEO);
  EXPECT_EQ(track.trackId, 1u);
  EXPECT_EQ(track.codec, "vp9");
  EXPECT_TRUE(track.extraData.empty());
  EXPECT_EQ(track.timescale, 1000u);
  EXPECT_EQ(track.defaultSampleDuration, 17u);
  EXPECT_EQ(track.width, 1920u);
  EXPECT_EQ(track.height, 1080u);
}

TEST(WebmInitSegment, ReadsAnOpusTrack)
{
  const Bytes init = InitSegment(OpusEntry());
  media::TrackInfo track;
  ASSERT_TRUE(webm::ParseInitSegment(init.data(), init.size(), track));
  EXPECT_EQ(track.type, media::TrackType::AUDIO);
  EXPECT_EQ(track.codec, "opus");
  EXPECT_EQ(track.extraData, OPUS_HEAD);
  EXPECT_EQ(track.sampleRate, 48000u);
  EXPECT_EQ(track.channels, 2u);
  EXPECT_EQ(track.bitsPerSample, 16u);
  EXPECT_EQ(track.defaultSampleDuration, 0u);
}

TEST(WebmInitSegment, ReadsTheVp9Profile)
{
  // YouTube's HDR VP9 (itag 330): profile 2, level 11, 10-bit, 4:2:0.
  const Bytes features{0x01, 0x01, 0x02, 0x02, 0x01, 0x0b, 0x03, 0x01, 0x0a, 0x04, 0x01, 0x00};
  const Bytes init = InitSegment(Cat({VideoEntry("V_VP9"), MakeElement(0x63A2, features)}));
  media::TrackInfo track;
  ASSERT_TRUE(webm::ParseInitSegment(init.data(), init.size(), track));
  EXPECT_EQ(track.profile, 2);
}

TEST(WebmInitSegment, HasNoProfileWithoutCodecPrivate)
{
  const Bytes init = InitSegment(VideoEntry("V_VP9"));
  media::TrackInfo track;
  ASSERT_TRUE(webm::ParseInitSegment(init.data(), init.size(), track));
  EXPECT_EQ(track.profile, -1);
}

TEST(WebmInitSegment, ReadsAnAv1Track)
{
  const Bytes init = InitSegment(VideoEntry("V_AV1"));
  media::TrackInfo track;
  ASSERT_TRUE(webm::ParseInitSegment(init.data(), init.size(), track));
  EXPECT_EQ(track.codec, "av1");
}

TEST(WebmInitSegment, LeavesUnknownCodecsUnnamed)
{
  const Bytes init = InitSegment(VideoEntry("V_MPEG4/ISO/AVC"));
  media::TrackInfo track;
  ASSERT_TRUE(webm::ParseInitSegment(init.data(), init.size(), track));
  EXPECT_TRUE(track.codec.empty());
}

TEST(WebmInitSegment, UsesTheTimecodeScale)
{
  const Bytes init = InitSegment(VideoEntry("V_VP9"), 100000);
  media::TrackInfo track;
  ASSERT_TRUE(webm::ParseInitSegment(init.data(), init.size(), track));
  EXPECT_EQ(track.timescale, 10000u);
  EXPECT_EQ(track.defaultSampleDuration, 167u);
}

TEST(WebmInitSegment, RefusesAScaleThatIsntWholeTicks)
{
  const Bytes init = InitSegment(VideoEntry("V_VP9"), 3);
  media::TrackInfo track;
  EXPECT_FALSE(webm::ParseInitSegment(init.data(), init.size(), track));
}

TEST(WebmInitSegment, FailsWithoutTracks)
{
  const Bytes init = MakeElement(0x18538067, MakeElement(0x1549A966, {}));
  media::TrackInfo track;
  EXPECT_FALSE(webm::ParseInitSegment(init.data(), init.size(), track));
}

TEST(WebmInitSegment, RecognisesWebm)
{
  const Bytes init = InitSegment(OpusEntry());
  EXPECT_TRUE(webm::IsWebm(init.data(), init.size()));
  const Bytes mp4{0, 0, 0, 8, 'f', 't', 'y', 'p'};
  EXPECT_FALSE(webm::IsWebm(mp4.data(), mp4.size()));
  EXPECT_FALSE(webm::IsWebm(mp4.data(), 2));
}
