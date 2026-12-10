/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "mp4/Mp4Samples.h"
#include "player/Downloader.h"
#include "sabr/SabrFakes.h"

#include <gtest/gtest.h>

using namespace sabr;
using namespace sabr::demux;
using namespace sabr::player;
using namespace sabrtest;
using namespace std::chrono_literals;

namespace
{

constexpr int32_t AUDIO_ITAG = 140;
constexpr int32_t VIDEO_ITAG = 137;
const DownloaderTiming FAST{1ms, 1ms};

/*! A reply with both formats' metadata (two segments each), init segments and first segments. */
Bytes FirstReply()
{
  Bytes reply;
  AddMetadata(reply, AUDIO_ITAG, 2000, 2);
  AddMetadata(reply, VIDEO_ITAG, 2000, 2);
  AddSegment(reply, 0, AUDIO_ITAG, 0, mp4test::InitSegmentFor("soun", 48000));
  AddSegment(reply, 1, VIDEO_ITAG, 0, mp4test::InitSegmentFor("vide", 90000));
  AddSegment(reply, 2, AUDIO_ITAG, 1, mp4test::MediaSegmentFor(0, 48000, 1, 0));
  AddSegment(reply, 3, VIDEO_ITAG, 1, mp4test::MediaSegmentFor(0, 90000, 1, 0));
  AddPolicy(reply, 0, {});
  return reply;
}

Bytes SecondReply()
{
  Bytes reply;
  AddSegment(reply, 0, AUDIO_ITAG, 2, mp4test::MediaSegmentFor(48000, 48000, 1, 1));
  AddSegment(reply, 1, VIDEO_ITAG, 2, mp4test::MediaSegmentFor(90000, 90000, 1, 1));
  return reply;
}

SessionConfig Config()
{
  SessionConfig config;
  config.url = "https://example.googlevideo.com/videoplayback?id=1";
  config.audioFormat = {AUDIO_ITAG, 1, ""};
  config.videoFormat = {VIDEO_ITAG, 2, ""};
  return config;
}

/*! Takes packets until the demuxer ends; how many it took, or -1 when it never ended. */
int Drain(Demuxer& demuxer)
{
  int count = 0;
  Packet packet;
  for (;;)
  {
    switch (demuxer.WaitForPacket(packet, 5000ms))
    {
      case ReadResult::PACKET:
        ++count;
        break;
      case ReadResult::ENDED:
        return count;
      case ReadResult::WAITING:
        return -1;
    }
  }
}

/*! A session, demuxer and downloader over a scripted transport. */
struct Rig
{
  FakeTransport transport;
  Session session{Config(), transport};
  Demuxer demuxer;
  Downloader downloader{session, demuxer, FAST};
};

} // namespace

TEST(PlayerDownloader, DownloadsToTheEnd)
{
  Rig rig;
  rig.transport.replies = {FirstReply(), SecondReply()};
  rig.downloader.Start();
  ASSERT_TRUE(rig.downloader.WaitForTracks(5000ms));
  EXPECT_EQ(Drain(rig.demuxer), 4);
  EXPECT_FALSE(rig.downloader.Failed());
  EXPECT_EQ(rig.downloader.DurationMs(), 2000);
  EXPECT_EQ(rig.transport.urls.size(), 2u);
}

TEST(PlayerDownloader, StopsOnAFatalError)
{
  Bytes refusal;
  Writer error;
  error.String(1, "sabr.malformed_config");
  AddPart(refusal, ump::PART_SABR_ERROR, error.Data());
  Rig rig;
  rig.transport.replies = {refusal};
  rig.downloader.Start();
  EXPECT_FALSE(rig.downloader.WaitForTracks(5000ms));
  EXPECT_EQ(Drain(rig.demuxer), 0);
  EXPECT_EQ(rig.downloader.Error().kind, ErrorKind::SERVER_REFUSED);
  EXPECT_EQ(rig.downloader.Error().detail, "sabr.malformed_config (0)");
}

TEST(PlayerDownloader, RetriesThenGivesUp)
{
  Rig rig;
  rig.downloader.Start();
  EXPECT_EQ(Drain(rig.demuxer), 0);
  EXPECT_EQ(rig.downloader.Error().kind, ErrorKind::REQUEST_FAILED);
  EXPECT_EQ(rig.transport.urls.size(), 4u);
}

TEST(PlayerDownloader, RecoversAfterAFailedRequest)
{
  Rig rig;
  rig.transport.replies = {Bytes{}, FirstReply(), SecondReply()};
  rig.downloader.Start();
  EXPECT_EQ(Drain(rig.demuxer), 4);
  EXPECT_FALSE(rig.downloader.Failed());
}

TEST(PlayerDownloader, StartsOverOnSeek)
{
  Rig rig;
  rig.transport.replies = {FirstReply(), SecondReply()};
  rig.downloader.Start();
  ASSERT_EQ(Drain(rig.demuxer), 4);
  rig.transport.replies = {SecondReply()};
  rig.downloader.Seek(1000);
  EXPECT_EQ(Drain(rig.demuxer), 2);
  EXPECT_EQ(rig.transport.urls.size(), 3u);
}

TEST(PlayerDownloader, SwitchesToAFormatTheDisplayCanShow)
{
  // Starting at 1080p on a 720p display: the second request asks for the 720p format.
  Bytes first;
  AddMetadata(first, AUDIO_ITAG, 2000, 2);
  AddMetadata(first, VIDEO_ITAG, 2000, 2);
  AddSegment(first, 0, AUDIO_ITAG, 0, mp4test::InitSegmentFor("soun", 48000));
  AddSegment(first, 1, VIDEO_ITAG, 0, mp4test::InitSegmentFor("vide", 90000));
  AddSegment(first, 2, AUDIO_ITAG, 1, mp4test::MediaSegmentFor(0, 48000, 1, 0));
  AddSegment(first, 3, VIDEO_ITAG, 1, mp4test::MediaSegmentFor(0, 90000, 1, 0));
  Rig rig;
  rig.transport.replies = {first, Bytes{}, Bytes{}, Bytes{}, Bytes{}};
  std::vector<int32_t> switches;
  rig.downloader.SetVideoCandidates(
      {{{136, 3, ""}, 2500000, 1280, 720}, {Config().videoFormat, 5000000, 1920, 1080}},
      [&switches](const VideoCandidate& format, uint64_t)
      { switches.push_back(format.format.itag); });
  rig.downloader.SetDisplaySize(1280, 720);
  rig.downloader.Start();
  Drain(rig.demuxer);
  rig.downloader.Stop();
  EXPECT_EQ(switches, (std::vector<int32_t>{136}));
  ASSERT_GE(rig.transport.bodies.size(), 2u);
  const auto fields = Fields(rig.transport.bodies[1]);
  const Bytes selected = fields.find(17)->second.Bytes();
  EXPECT_EQ(Fields(selected).find(1)->second.value, 136u);
  const Bytes state = fields.find(1)->second.Bytes();
  EXPECT_EQ(Fields(state).find(19)->second.value, 720u);
  EXPECT_EQ(Fields(state).find(21)->second.value, 720u);
}

TEST(PlayerDownloader, WaitsWhileEnoughIsHeld)
{

  Rig rig;
  rig.transport.replies = {FirstReply(), SecondReply()};
  // Nothing past the first reply is needed while playback hasn't moved and the target is tiny.
  Bytes policy;
  Writer tiny;
  tiny.Varint(1, 1);
  tiny.Varint(2, 1);
  AddPart(policy, ump::PART_NEXT_REQUEST_POLICY, tiny.Data());
  rig.transport.replies.front().insert(rig.transport.replies.front().end(), policy.begin(),
                                       policy.end());
  rig.downloader.Start();
  ASSERT_TRUE(rig.downloader.WaitForTracks(5000ms));
  std::this_thread::sleep_for(50ms);
  EXPECT_EQ(rig.transport.urls.size(), 1u);
  rig.downloader.SetPlayerTime(5000);
  EXPECT_EQ(Drain(rig.demuxer), 4);
  EXPECT_EQ(rig.transport.urls.size(), 2u);
}

TEST(PlayerDownloader, PlaysAnotherAudioTrackAfterTheSeek)
{
  Rig rig;
  rig.transport.replies = {FirstReply(), SecondReply()};
  rig.downloader.Start();
  ASSERT_EQ(Drain(rig.demuxer), 4);
  AudioTrack german;
  german.format = {AUDIO_ITAG, 77, ""};
  german.id = "de.3";
  rig.downloader.SelectAudioTrack(german);
  rig.transport.replies = {SecondReply()};
  rig.downloader.Seek(1000);
  Drain(rig.demuxer);
  rig.downloader.Stop();
  ASSERT_GE(rig.transport.bodies.size(), 3u);
  const auto fields = Fields(rig.transport.bodies[2]);
  const Bytes audio = fields.find(16)->second.Bytes();
  EXPECT_EQ(Fields(audio).find(2)->second.value, 77u);
  const Bytes state = fields.find(1)->second.Bytes();
  EXPECT_EQ(Fields(state).find(69)->second.String(), "de.3");
}

TEST(PlayerDownloader, SwitchesDownUnderABandwidthCap)
{
  // A reply of over 64 KB gives an estimate; the 1 Mbit/s cap keeps the choice to the 480p format.
  Bytes first;
  AddMetadata(first, AUDIO_ITAG, 2000, 2);
  AddMetadata(first, VIDEO_ITAG, 2000, 2);
  AddSegment(first, 0, AUDIO_ITAG, 0, mp4test::InitSegmentFor("soun", 48000));
  AddSegment(first, 1, VIDEO_ITAG, 0, mp4test::InitSegmentFor("vide", 90000));
  AddSegment(first, 2, AUDIO_ITAG, 1, mp4test::MediaSegmentFor(0, 48000, 1, 0));
  AddSegment(first, 3, VIDEO_ITAG, 1, mp4test::MediaSegmentFor(0, 90000, 1, 0));
  AddPart(first, 67, Bytes(70 * 1024, 0));
  Rig rig;
  rig.transport.replies = {first, Bytes{}, Bytes{}, Bytes{}, Bytes{}};
  std::vector<int32_t> switches;
  rig.downloader.SetVideoCandidates(
      {{{135, 3, ""}, 600000, 854, 480}, {Config().videoFormat, 5000000, 1920, 1080}},
      [&switches](const VideoCandidate& format, uint64_t)
      { switches.push_back(format.format.itag); });
  rig.downloader.SetMaxBandwidth(1000000);
  rig.downloader.Start();
  Drain(rig.demuxer);
  rig.downloader.Stop();
  EXPECT_EQ(switches, (std::vector<int32_t>{135}));
  const Bytes state = Fields(rig.transport.bodies[1]).find(1)->second.Bytes();
  EXPECT_LE(Fields(state).find(23)->second.value, 125000u);
}
