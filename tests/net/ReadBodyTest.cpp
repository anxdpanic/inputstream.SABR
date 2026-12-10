/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "net/ReadBody.h"
#include "sabr/SabrFakes.h"

#include <gtest/gtest.h>

using sabr::net::ReadBody;
using sabrtest::Bytes;
using sabrtest::ChunkedReply;

TEST(NetReadBody, ReadsAWholeBody)
{
  ChunkedReply reply(Bytes{'u', 'r', 'l', '=', 'x', '&', 'a', '=', 'b'}, false);
  std::string body;
  ASSERT_TRUE(ReadBody(reply, 100, body));
  EXPECT_EQ(body, "url=x&a=b");
}

TEST(NetReadBody, RefusesABodyOverTheLimit)
{
  ChunkedReply reply(Bytes(50, 'x'), false);
  std::string body;
  EXPECT_FALSE(ReadBody(reply, 20, body));
}

TEST(NetReadBody, FailsOnANetworkError)
{
  ChunkedReply reply(Bytes{'a', 'b'}, true);
  std::string body;
  EXPECT_FALSE(ReadBody(reply, 100, body));
}
