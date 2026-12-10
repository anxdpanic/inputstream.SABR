/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "sabr/Error.h"

#include <gtest/gtest.h>

using namespace sabr;

TEST(SabrError, StartsUnset)
{
  EXPECT_FALSE(Error().IsSet());
  EXPECT_TRUE((Error{ErrorKind::REQUEST_FAILED, ""}).IsSet());
}

TEST(SabrError, DescribesKindsWithoutADetail)
{
  EXPECT_EQ(Describe({ErrorKind::PO_TOKEN_REQUIRED, ""}),
            "YouTube wants a PO token for this stream");
  EXPECT_EQ(Describe({ErrorKind::NO_ADDRESS, ""}), "no SABR address");
}

TEST(SabrError, PutsTheDetailInTheDescription)
{
  EXPECT_EQ(Describe({ErrorKind::PROPERTY_MISSING, "inputstream.sabr.video_format"}),
            "missing inputstream.sabr.video_format");
  EXPECT_EQ(Describe({ErrorKind::SERVER_REFUSED, "sabr.malformed_config (1)"}),
            "YouTube refused the SABR request: sabr.malformed_config (1)");
  EXPECT_EQ(Describe({ErrorKind::MALFORMED_REPLY, "media header"}),
            "a SABR media header was malformed");
}

TEST(SabrError, DescribesEveryKind)
{
  for (int kind = static_cast<int>(ErrorKind::NONE);
       kind <= static_cast<int>(ErrorKind::AUDIO_CODEC_UNSUPPORTED); ++kind)
    EXPECT_NE(Describe({static_cast<ErrorKind>(kind), "x"}), "unknown error") << kind;
}
