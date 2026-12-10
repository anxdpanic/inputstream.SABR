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

std::string ErrorFor(const Properties& properties)
{
  PlaybackProperties out;
  std::string error;
  EXPECT_FALSE(ReadProperties(URL, properties, out, error));
  return error;
}
} // namespace

TEST(SabrProperties, ReadsAllProperties)
{
  Properties properties = Complete();
  properties["inputstream.sabr.po_token"] = "BAU";
  properties["inputstream.sabr.user_agent"] = "com.google.android.youtube/20.10.38";
  PlaybackProperties out;
  std::string error;
  ASSERT_TRUE(ReadProperties(URL, properties, out, error)) << error;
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
  std::string error;
  ASSERT_TRUE(ReadProperties(URL, Complete(), out, error)) << error;
  EXPECT_TRUE(out.session.poToken.empty());
  EXPECT_TRUE(out.userAgent.empty());
}

TEST(SabrProperties, NamesTheMissingProperty)
{
  Properties properties = Complete();
  properties.erase("inputstream.sabr.video_format");
  EXPECT_EQ(ErrorFor(properties), "missing inputstream.sabr.video_format");
}

TEST(SabrProperties, TreatsAnEmptyValueAsMissing)
{
  Properties properties = Complete();
  properties["inputstream.sabr.client_version"] = "";
  EXPECT_EQ(ErrorFor(properties), "missing inputstream.sabr.client_version");
}

TEST(SabrProperties, RejectsMalformedValues)
{
  Properties properties = Complete();
  properties["inputstream.sabr.ustreamer_config"] = "!!";
  EXPECT_EQ(ErrorFor(properties), "inputstream.sabr.ustreamer_config isn't base64");
  properties = Complete();
  properties["inputstream.sabr.client_name"] = "ANDROID";
  EXPECT_EQ(ErrorFor(properties), "inputstream.sabr.client_name isn't a number");
  properties = Complete();
  properties["inputstream.sabr.audio_format"] = "140";
  EXPECT_EQ(ErrorFor(properties), "inputstream.sabr.audio_format isn't itag:lastModified[:xtags]");
}

TEST(SabrProperties, RequiresAnAddress)
{
  PlaybackProperties out;
  std::string error;
  EXPECT_FALSE(ReadProperties("", Complete(), out, error));
  EXPECT_EQ(error, "no SABR address");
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
