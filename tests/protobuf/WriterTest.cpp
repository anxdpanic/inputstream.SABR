/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "protobuf/Writer.h"

#include <gtest/gtest.h>

using sabr::protobuf::Writer;
using Bytes = std::vector<uint8_t>;

TEST(ProtobufWriter, WritesSmallVarint)
{
  Writer writer;
  writer.Varint(1, 150);
  EXPECT_EQ(writer.Data(), (Bytes{0x08, 0x96, 0x01}));
}

TEST(ProtobufWriter, WritesZeroVarint)
{
  Writer writer;
  writer.Varint(4, 0);
  EXPECT_EQ(writer.Data(), (Bytes{0x20, 0x00}));
}

TEST(ProtobufWriter, WritesLargestVarint)
{
  Writer writer;
  writer.Varint(1, UINT64_MAX);
  EXPECT_EQ(writer.Data(),
            (Bytes{0x08, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x01}));
}

TEST(ProtobufWriter, WritesMultiByteFieldNumber)
{
  Writer writer;
  writer.Varint(28, 1);
  EXPECT_EQ(writer.Data(), (Bytes{0xE0, 0x01, 0x01}));
}

TEST(ProtobufWriter, WritesBool)
{
  Writer writer;
  writer.Bool(2, true);
  writer.Bool(3, false);
  EXPECT_EQ(writer.Data(), (Bytes{0x10, 0x01, 0x18, 0x00}));
}

TEST(ProtobufWriter, WritesString)
{
  Writer writer;
  writer.String(2, "testing");
  EXPECT_EQ(writer.Data(), (Bytes{0x12, 0x07, 't', 'e', 's', 't', 'i', 'n', 'g'}));
}

TEST(ProtobufWriter, WritesEmptyBytes)
{
  Writer writer;
  writer.Bytes(5, {});
  EXPECT_EQ(writer.Data(), (Bytes{0x2A, 0x00}));
}

TEST(ProtobufWriter, WritesNestedMessage)
{
  Writer inner;
  inner.Varint(1, 150);
  Writer outer;
  outer.Message(3, inner);
  EXPECT_EQ(outer.Data(), (Bytes{0x1A, 0x03, 0x08, 0x96, 0x01}));
}

TEST(ProtobufWriter, KeepsFieldOrder)
{
  Writer writer;
  writer.Varint(2, 1);
  writer.Varint(1, 2);
  EXPECT_EQ(writer.Data(), (Bytes{0x10, 0x01, 0x08, 0x02}));
}
