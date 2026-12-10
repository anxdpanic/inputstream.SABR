/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "sabr/Reload.h"
#include "sabr/SabrFakes.h"

#include <gtest/gtest.h>

using namespace sabr;
using Bytes = std::vector<uint8_t>;

TEST(SabrReload, ReadsAnAddresssExpiry)
{
  EXPECT_EQ(
      AddressExpiry("https://rr1---sn-x.googlevideo.com/videoplayback?expire=1796929765&ei=a"),
      1796929765);
  EXPECT_EQ(AddressExpiry("https://host/videoplayback?ei=a"), 0);
  EXPECT_EQ(AddressExpiry("https://host/videoplayback?expire=soon"), 0);
}

TEST(SabrReload, BuildsTheReloadAddress)
{
  EXPECT_EQ(
      ReloadRequestUrl("http://127.0.0.1:61152/sabr/reload?video=abc", ReloadReason::EXPIRED, ""),
      "http://127.0.0.1:61152/sabr/reload?video=abc&reason=expired");
  EXPECT_EQ(ReloadRequestUrl("http://127.0.0.1:61152/reload", ReloadReason::REQUESTED, "Ab+/=_-"),
            "http://127.0.0.1:61152/reload?reason=requested&token=Ab%2B%2F%3D_-");
}

TEST(SabrReload, ReadsAReply)
{
  ReloadInfo info;
  ASSERT_TRUE(ParseReloadReply("url=https%3A%2F%2Fhost%2Fvideoplayback%3Fexpire%3D2%26id%3D3"
                               "&ustreamer_config=AQID&po_token=BAU",
                               info));
  EXPECT_EQ(info.url, "https://host/videoplayback?expire=2&id=3");
  EXPECT_EQ(info.ustreamerConfig, (Bytes{1, 2, 3}));
  EXPECT_EQ(info.poToken, (Bytes{4, 5}));
}

TEST(SabrReload, LeavesThePoTokenOut)
{
  ReloadInfo info;
  info.poToken = {9};
  ASSERT_TRUE(ParseReloadReply("url=https%3A%2F%2Fhost%2Fv&ustreamer_config=AQID", info));
  EXPECT_TRUE(info.poToken.empty());
}

TEST(SabrReload, RejectsAnIncompleteReply)
{
  ReloadInfo info;
  EXPECT_FALSE(ParseReloadReply("ustreamer_config=AQID", info));
  EXPECT_FALSE(ParseReloadReply("url=https%3A%2F%2Fhost%2Fv", info));
  EXPECT_FALSE(ParseReloadReply("url=https%3A%2F%2Fhost%2Fv&ustreamer_config=!!", info));
  EXPECT_FALSE(ParseReloadReply("", info));
}

TEST(SabrReload, AsksTheCallerForAReload)
{
  sabrtest::FakeTransport transport;
  transport.getReplies = {"url=https%3A%2F%2Fhost%2Fv&ustreamer_config=AQID"};
  ReloadInfo info;
  ASSERT_TRUE(
      RequestReload(transport, "http://127.0.0.1:1/reload", ReloadReason::REQUESTED, "t", info));
  EXPECT_EQ(transport.getUrls,
            (std::vector<std::string>{"http://127.0.0.1:1/reload?reason=requested&token=t"}));
  EXPECT_EQ(info.url, "https://host/v");
}

TEST(SabrReload, FailsWhenTheCallerDoesnt)
{
  sabrtest::FakeTransport transport;
  ReloadInfo info;
  EXPECT_FALSE(
      RequestReload(transport, "http://127.0.0.1:1/reload", ReloadReason::EXPIRED, "", info));
  transport.getReplies = {"error=gone"};
  EXPECT_FALSE(
      RequestReload(transport, "http://127.0.0.1:1/reload", ReloadReason::EXPIRED, "", info));
}
