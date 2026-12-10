/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "protobuf/Reader.h"
#include "protobuf/Writer.h"

#include <gtest/gtest.h>

using namespace sabr::protobuf;
using Bytes = std::vector<uint8_t>;

TEST(ProtobufReader, ReadsVarint)
{
  const Bytes data{0x08, 0x96, 0x01};
  Reader reader(data);
  Field field;
  ASSERT_TRUE(reader.Next(field));
  EXPECT_EQ(field.number, 1u);
  EXPECT_EQ(field.wireType, WIRE_VARINT);
  EXPECT_EQ(field.value, 150u);
  EXPECT_FALSE(reader.Next(field));
  EXPECT_FALSE(reader.Failed());
}

TEST(ProtobufReader, ReadsWhatTheWriterWrote)
{
  Writer inner;
  inner.Varint(1, 7);
  Writer writer;
  writer.Varint(28, UINT64_MAX);
  writer.String(17, "2.20261201");
  writer.Message(19, inner);
  Reader reader(writer.Data());

  Field field;
  ASSERT_TRUE(reader.Next(field));
  EXPECT_EQ(field.number, 28u);
  EXPECT_EQ(field.value, UINT64_MAX);
  ASSERT_TRUE(reader.Next(field));
  EXPECT_EQ(field.number, 17u);
  EXPECT_EQ(field.String(), "2.20261201");
  ASSERT_TRUE(reader.Next(field));
  EXPECT_EQ(field.number, 19u);
  Reader nested = field.Message();
  Field innerField;
  ASSERT_TRUE(nested.Next(innerField));
  EXPECT_EQ(innerField.value, 7u);
  EXPECT_FALSE(reader.Next(field));
  EXPECT_FALSE(reader.Failed());
}

TEST(ProtobufReader, ReadsFixedWidthValues)
{
  const Bytes data{0x09, 1, 2, 3, 4, 5, 6, 7, 8, 0x15, 0xAA, 0xBB, 0xCC, 0xDD};
  Reader reader(data);
  Field field;
  ASSERT_TRUE(reader.Next(field));
  EXPECT_EQ(field.wireType, WIRE_FIXED64);
  EXPECT_EQ(field.value, 0x0807060504030201u);
  ASSERT_TRUE(reader.Next(field));
  EXPECT_EQ(field.wireType, WIRE_FIXED32);
  EXPECT_EQ(field.value, 0xDDCCBBAAu);
}

TEST(ProtobufReader, CopiesBytes)
{
  const Bytes data{0x2A, 0x03, 0x00, 0xFF, 0x10};
  Reader reader(data);
  Field field;
  ASSERT_TRUE(reader.Next(field));
  EXPECT_EQ(field.Bytes(), (Bytes{0x00, 0xFF, 0x10}));
}

TEST(ProtobufReader, ReadsEmptyMessage)
{
  Reader reader(nullptr, 0);
  Field field;
  EXPECT_FALSE(reader.Next(field));
  EXPECT_FALSE(reader.Failed());
}

TEST(ProtobufReader, FailsOnTruncatedVarint)
{
  const Bytes data{0x08, 0x96};
  Reader reader(data);
  Field field;
  EXPECT_FALSE(reader.Next(field));
  EXPECT_TRUE(reader.Failed());
}

TEST(ProtobufReader, FailsOnLengthPastTheEnd)
{
  const Bytes data{0x12, 0x05, 'a', 'b'};
  Reader reader(data);
  Field field;
  EXPECT_FALSE(reader.Next(field));
  EXPECT_TRUE(reader.Failed());
}

TEST(ProtobufReader, FailsOnTruncatedFixedValue)
{
  const Bytes data{0x0D, 0x01, 0x02};
  Reader reader(data);
  Field field;
  EXPECT_FALSE(reader.Next(field));
  EXPECT_TRUE(reader.Failed());
}

TEST(ProtobufReader, FailsOnGroupWireType)
{
  const Bytes data{0x0B};
  Reader reader(data);
  Field field;
  EXPECT_FALSE(reader.Next(field));
  EXPECT_TRUE(reader.Failed());
}

TEST(ProtobufReader, FailsOnFieldNumberZero)
{
  const Bytes data{0x00, 0x01};
  Reader reader(data);
  Field field;
  EXPECT_FALSE(reader.Next(field));
  EXPECT_TRUE(reader.Failed());
}

TEST(ProtobufReader, FailsOnOverlongVarint)
{
  const Bytes data{0x08, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x01};
  Reader reader(data);
  Field field;
  EXPECT_FALSE(reader.Next(field));
  EXPECT_TRUE(reader.Failed());
}
