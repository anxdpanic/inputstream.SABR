/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "sabr/Properties.h"

#include <gtest/gtest.h>

using namespace sabr;
using Bytes = std::vector<uint8_t>;
using Properties = std::map<std::string, std::string>;

namespace
{
const std::string URL = "https://example.googlevideo.com/videoplayback?id=1";

Properties Complete()
{
  return {
      {"inputstream.sabr.ustreamer_config", "AQID"},
      {"inputstream.sabr.audio_format", "140:1700000000000000"},
      {"inputstream.sabr.video_format", "137:1700000000000001:CgcSBWVuLVVT"},
      {"inputstream.sabr.client_name", "3"},
      {"inputstream.sabr.client_version", "20.10.38"},
  };
}

Error ErrorFor(const Properties& properties)
{
  PlaybackProperties out;
  Error error;
  EXPECT_FALSE(ReadProperties(URL, properties, out, error));
  return error;
}

void ExpectError(const Error& error, ErrorKind kind, const std::string& detail)
{
  EXPECT_EQ(error.kind, kind);
  EXPECT_EQ(error.detail, detail);
}
} // namespace

TEST(SabrProperties, ReadsAllProperties)
{
  Properties properties = Complete();
  properties["inputstream.sabr.po_token"] = "BAU";
  properties["inputstream.sabr.user_agent"] = "com.google.android.youtube/20.10.38";
  PlaybackProperties out;
  Error error;
  ASSERT_TRUE(ReadProperties(URL, properties, out, error)) << Describe(error);
  EXPECT_EQ(out.session.url, URL);
  EXPECT_EQ(out.session.ustreamerConfig, (Bytes{1, 2, 3}));
  EXPECT_EQ(out.session.audioFormat.itag, 140);
  EXPECT_EQ(out.session.audioFormat.lastModified, 1700000000000000u);
  EXPECT_TRUE(out.session.audioFormat.xtags.empty());
  EXPECT_EQ(out.session.videoFormat.xtags, "CgcSBWVuLVVT");
  EXPECT_EQ(out.session.client.clientName, 3);
  EXPECT_EQ(out.session.client.clientVersion, "20.10.38");
  EXPECT_EQ(out.session.poToken, (Bytes{4, 5}));
  EXPECT_EQ(out.userAgent, "com.google.android.youtube/20.10.38");
}

TEST(SabrProperties, LeavesOptionalPropertiesEmpty)
{
  PlaybackProperties out;
  Error error;
  ASSERT_TRUE(ReadProperties(URL, Complete(), out, error)) << Describe(error);
  EXPECT_TRUE(out.session.poToken.empty());
  EXPECT_TRUE(out.userAgent.empty());
}

TEST(SabrProperties, NamesTheMissingProperty)
{
  Properties properties = Complete();
  properties.erase("inputstream.sabr.video_format");
  ExpectError(ErrorFor(properties), ErrorKind::PROPERTY_MISSING, "inputstream.sabr.video_format");
}

TEST(SabrProperties, TreatsAnEmptyValueAsMissing)
{
  Properties properties = Complete();
  properties["inputstream.sabr.client_version"] = "";
  ExpectError(ErrorFor(properties), ErrorKind::PROPERTY_MISSING, "inputstream.sabr.client_version");
}

TEST(SabrProperties, RejectsMalformedValues)
{
  Properties properties = Complete();
  properties["inputstream.sabr.ustreamer_config"] = "!!";
  ExpectError(ErrorFor(properties), ErrorKind::PROPERTY_MALFORMED,
              "inputstream.sabr.ustreamer_config");
  properties = Complete();
  properties["inputstream.sabr.client_name"] = "ANDROID";
  ExpectError(ErrorFor(properties), ErrorKind::PROPERTY_MALFORMED, "inputstream.sabr.client_name");
  properties = Complete();
  properties["inputstream.sabr.audio_format"] = "140";
  ExpectError(ErrorFor(properties), ErrorKind::PROPERTY_MALFORMED, "inputstream.sabr.audio_format");
}

TEST(SabrProperties, RequiresAnAddress)
{
  PlaybackProperties out;
  Error error;
  EXPECT_FALSE(ReadProperties("", Complete(), out, error));
  EXPECT_EQ(error.kind, ErrorKind::NO_ADDRESS);
}

TEST(SabrFormatIdText, ParsesEachForm)
{
  FormatId format;
  ASSERT_TRUE(ParseFormatId("251:42", format));
  EXPECT_EQ(format.itag, 251);
  EXPECT_EQ(format.lastModified, 42u);
  ASSERT_TRUE(ParseFormatId("251:42:a:b", format));
  EXPECT_EQ(format.xtags, "a:b");
  EXPECT_FALSE(ParseFormatId("x:42", format));
  EXPECT_FALSE(ParseFormatId("251:", format));
  EXPECT_FALSE(ParseFormatId("251:4x", format));
}

TEST(SabrVideoCandidates, ParsesEachEntry)
{
  std::vector<VideoCandidate> candidates;
  ASSERT_TRUE(
      ParseVideoCandidates("136:11|1500000|1280|720,137:22:xt|4000000|1920|1080", candidates));
  ASSERT_EQ(candidates.size(), 2u);
  EXPECT_EQ(candidates[0].format.itag, 136);
  EXPECT_EQ(candidates[0].bitrate, 1500000u);
  EXPECT_EQ(candidates[0].width, 1280u);
  EXPECT_EQ(candidates[0].height, 720u);
  EXPECT_EQ(candidates[1].format.xtags, "xt");
  EXPECT_EQ(candidates[1].height, 1080u);
}

TEST(SabrVideoCandidates, RejectsMalformedEntries)
{
  std::vector<VideoCandidate> candidates;
  EXPECT_FALSE(ParseVideoCandidates("", candidates));
  EXPECT_FALSE(ParseVideoCandidates("136:11|1500000|1280", candidates));
  EXPECT_FALSE(ParseVideoCandidates("136:11|fast|1280|720", candidates));
  EXPECT_FALSE(ParseVideoCandidates("136:11|1|2|3,", candidates));
}

TEST(SabrProperties, ReadsVideoCandidates)
{
  Properties properties = Complete();
  properties["inputstream.sabr.video_formats"] =
      "136:5|1500000|1280|720,137:1700000000000001:CgcSBWVuLVVT|4000000|1920|1080";
  PlaybackProperties out;
  Error error;
  ASSERT_TRUE(ReadProperties(URL, properties, out, error)) << Describe(error);
  ASSERT_EQ(out.videoCandidates.size(), 2u);
  EXPECT_EQ(out.videoCandidates[0].height, 720u);
}

TEST(SabrProperties, HasNoCandidatesWithoutTheProperty)
{
  PlaybackProperties out;
  Error error;
  ASSERT_TRUE(ReadProperties(URL, Complete(), out, error)) << Describe(error);
  EXPECT_TRUE(out.videoCandidates.empty());
}

TEST(SabrProperties, RequiresTheStartingFormatAmongTheCandidates)
{
  Properties properties = Complete();
  properties["inputstream.sabr.video_formats"] = "136:5|1500000|1280|720";
  ExpectError(ErrorFor(properties), ErrorKind::PROPERTY_MALFORMED,
              "inputstream.sabr.video_formats");
}

TEST(SabrAudioTracks, ParsesEachTrack)
{
  std::vector<AudioTrack> tracks;
  ASSERT_TRUE(ParseAudioTracks("140:1|en.4|en|do|English%20original,"
                               "140:2:dGVzdA|es-US.3|es-US|u|Espa%C3%B1ol%20(dubbed)",
                               tracks));
  ASSERT_EQ(tracks.size(), 2u);
  EXPECT_EQ(tracks[0].format.lastModified, 1u);
  EXPECT_EQ(tracks[0].id, "en.4");
  EXPECT_EQ(tracks[0].language, "en");
  EXPECT_EQ(tracks[0].name, "English original");
  EXPECT_TRUE(tracks[0].isDefault);
  EXPECT_TRUE(tracks[0].original);
  EXPECT_FALSE(tracks[0].dubbed);
  EXPECT_EQ(tracks[1].format.xtags, "dGVzdA");
  EXPECT_EQ(tracks[1].name, "Espa\xc3\xb1ol (dubbed)");
  EXPECT_FALSE(tracks[1].isDefault);
  EXPECT_TRUE(tracks[1].dubbed);
}

TEST(SabrAudioTracks, RejectsMalformedTracks)
{
  std::vector<AudioTrack> tracks;
  EXPECT_FALSE(ParseAudioTracks("", tracks));
  EXPECT_FALSE(ParseAudioTracks("140:1|en.4|en|d", tracks));
  EXPECT_FALSE(ParseAudioTracks("140|en.4|en|d|English", tracks));
  EXPECT_FALSE(ParseAudioTracks("140:1|en.4|en|d|50%", tracks));
  EXPECT_FALSE(ParseAudioTracks("140:1|en.4|en|d|English|fast", tracks));
  EXPECT_FALSE(ParseAudioTracks("140:1|en.4|en|d|English|1|2", tracks));
}

TEST(SabrAudioTracks, ReadsBitratesAndSeveralFormatsOfATrack)
{
  std::vector<AudioTrack> formats;
  ASSERT_TRUE(ParseAudioTracks("251:1|en.4|en|do|English|135000,140:2|en.4|en|do|English|129000,"
                               "140:3|de.3|de|u|Deutsch",
                               formats));
  ASSERT_EQ(formats.size(), 3u);
  EXPECT_EQ(formats[0].bitrate, 135000u);
  EXPECT_EQ(formats[2].bitrate, 0u);
  const std::vector<AudioTrack> tracks = DistinctTracks(formats);
  ASSERT_EQ(tracks.size(), 2u);
  EXPECT_EQ(tracks[0].format.itag, 251);
  EXPECT_EQ(tracks[1].id, "de.3");
  const std::vector<AudioTrack> english = FormatsOfTrack(formats, "en.4");
  ASSERT_EQ(english.size(), 2u);
  EXPECT_EQ(english[1].format.itag, 140);
}

TEST(SabrProperties, ReadsAudioTracks)
{
  Properties properties = Complete();
  properties["inputstream.sabr.audio_tracks"] =
      "140:1700000000000000|en.4|en|do|English,140:5|de.3|de|u|Deutsch";
  PlaybackProperties out;
  Error error;
  ASSERT_TRUE(ReadProperties(URL, properties, out, error)) << Describe(error);
  ASSERT_EQ(out.audioTracks.size(), 2u);
  EXPECT_EQ(out.audioTracks[1].language, "de");
}

TEST(SabrProperties, RequiresTheStartingAudioAmongTheTracks)
{
  Properties properties = Complete();
  properties["inputstream.sabr.audio_tracks"] = "140:5|de.3|de|u|Deutsch";
  ExpectError(ErrorFor(properties), ErrorKind::PROPERTY_MALFORMED, "inputstream.sabr.audio_tracks");
}

TEST(SabrProperties, ReadsTheBandwidthCap)
{
  Properties properties = Complete();
  properties["inputstream.sabr.max_bandwidth"] = "2500000";
  PlaybackProperties out;
  Error error;
  ASSERT_TRUE(ReadProperties(URL, properties, out, error)) << Describe(error);
  EXPECT_EQ(out.maxBandwidth, 2500000u);
  properties["inputstream.sabr.max_bandwidth"] = "fast";
  ExpectError(ErrorFor(properties), ErrorKind::PROPERTY_MALFORMED,
              "inputstream.sabr.max_bandwidth");
}

TEST(SabrProperties, ReadsTheReloadAddress)
{
  Properties properties = Complete();
  properties["inputstream.sabr.reload_url"] = "http://127.0.0.1:61152/sabr/reload?video=abc";
  PlaybackProperties out;
  Error error;
  ASSERT_TRUE(ReadProperties(URL, properties, out, error)) << Describe(error);
  EXPECT_EQ(out.reloadUrl, "http://127.0.0.1:61152/sabr/reload?video=abc");
  ASSERT_TRUE(ReadProperties(URL, Complete(), out = {}, error));
  EXPECT_TRUE(out.reloadUrl.empty());
  properties["inputstream.sabr.reload_url"] = "plugin://plugin.video.example/reload";
  ExpectError(ErrorFor(properties), ErrorKind::PROPERTY_MALFORMED, "inputstream.sabr.reload_url");
}

TEST(SabrProperties, ReadsThePlayerAddress)
{
  Properties properties = Complete();
  properties["inputstream.sabr.player_url"] =
      "https://www.youtube.com/s/player/b6fad11a/tv-player-ias-tcl.vflset/tv-player-ias-tcl.js";
  PlaybackProperties out;
  Error error;
  ASSERT_TRUE(ReadProperties(URL, properties, out, error)) << Describe(error);
  EXPECT_EQ(
      out.playerUrl,
      "https://www.youtube.com/s/player/b6fad11a/tv-player-ias-tcl.vflset/tv-player-ias-tcl.js");
  ASSERT_TRUE(ReadProperties(URL, Complete(), out = {}, error));
  EXPECT_TRUE(out.playerUrl.empty());
  properties["inputstream.sabr.player_url"] = "/s/player/b6fad11a/base.js";
  ExpectError(ErrorFor(properties), ErrorKind::PROPERTY_MALFORMED, "inputstream.sabr.player_url");
}
