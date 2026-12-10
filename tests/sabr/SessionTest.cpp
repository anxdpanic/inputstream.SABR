/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "protobuf/Reader.h"
#include "protobuf/Writer.h"
#include "sabr/Session.h"
#include "ump/PartType.h"

#include <deque>

#include <gtest/gtest.h>

using namespace sabr;
using sabr::protobuf::Writer;
using Bytes = std::vector<uint8_t>;

namespace
{

constexpr int32_t AUDIO_ITAG = 140;
constexpr int32_t VIDEO_ITAG = 137;

/*! A reply body served in small chunks, to exercise reassembly. */
class ChunkedReply : public net::ResponseStream
{
public:
  ChunkedReply(Bytes body, bool failAtEnd) : m_body(std::move(body)), m_failAtEnd(failAtEnd) {}

  int Read(uint8_t* buffer, size_t size) override
  {
    const size_t count = std::min({size, m_body.size() - m_pos, size_t{7}});
    if (count == 0)
      return m_failAtEnd ? -1 : 0;
    std::copy(m_body.begin() + m_pos, m_body.begin() + m_pos + count, buffer);
    m_pos += count;
    return static_cast<int>(count);
  }

private:
  Bytes m_body;
  bool m_failAtEnd;
  size_t m_pos = 0;
};

/*! Serves queued replies in order and records each request. */
class FakeTransport : public net::Transport
{
public:
  std::unique_ptr<net::ResponseStream> Post(const std::string& url, const Bytes& body) override
  {
    urls.push_back(url);
    bodies.push_back(body);
    if (replies.empty() || replies.front().empty())
    {
      if (!replies.empty())
        replies.pop_front();
      return nullptr;
    }
    Bytes reply = replies.front();
    replies.pop_front();
    return std::make_unique<ChunkedReply>(reply, failAtEnd);
  }

  std::deque<Bytes> replies;
  std::vector<std::string> urls;
  std::vector<Bytes> bodies;
  bool failAtEnd = false;
};

struct Segment
{
  FormatId format;
  bool init;
  int32_t sequenceNumber;
  Bytes data;
};

class RecordingSink : public SegmentSink
{
public:
  void OnInitSegment(const FormatId& format, const Bytes& data) override
  {
    segments.push_back({format, true, 0, data});
  }

  void OnMediaSegment(const FormatId& format, const MediaHeader& header, const Bytes& data) override
  {
    segments.push_back({format, false, header.sequenceNumber, data});
  }

  std::vector<Segment> segments;
};

Bytes UmpVarint(uint32_t value)
{
  if (value < 0x80)
    return {static_cast<uint8_t>(value)};
  return {0xF0, static_cast<uint8_t>(value), static_cast<uint8_t>(value >> 8),
          static_cast<uint8_t>(value >> 16), static_cast<uint8_t>(value >> 24)};
}

void AddPart(Bytes& reply, uint32_t type, const Bytes& payload)
{
  for (const Bytes& piece :
       {UmpVarint(type), UmpVarint(static_cast<uint32_t>(payload.size())), payload})
    reply.insert(reply.end(), piece.begin(), piece.end());
}

void AddSegment(Bytes& reply, uint8_t headerId, int32_t itag, int32_t number, const Bytes& data)
{
  Writer header;
  header.Varint(1, headerId);
  header.Varint(3, static_cast<uint64_t>(itag));
  header.Bool(8, number == 0);
  header.Varint(9, static_cast<uint64_t>(number));
  header.Varint(11, static_cast<uint64_t>(number > 0 ? (number - 1) * 5000 : 0));
  header.Varint(12, number > 0 ? 5000 : 0);
  AddPart(reply, ump::PART_MEDIA_HEADER, header.Data());
  // The bytes come in two MEDIA parts, as large segments do.
  const size_t half = data.size() / 2;
  Bytes first{headerId};
  first.insert(first.end(), data.begin(), data.begin() + half);
  Bytes second{headerId};
  second.insert(second.end(), data.begin() + half, data.end());
  AddPart(reply, ump::PART_MEDIA, first);
  AddPart(reply, ump::PART_MEDIA, second);
  AddPart(reply, ump::PART_MEDIA_END, {headerId});
}

void AddMetadata(Bytes& reply, int32_t itag, int64_t endTimeMs, int64_t endSegment)
{
  Writer id;
  id.Varint(1, static_cast<uint64_t>(itag));
  Writer metadata;
  metadata.Message(2, id);
  metadata.Varint(3, static_cast<uint64_t>(endTimeMs));
  metadata.Varint(4, static_cast<uint64_t>(endSegment));
  AddPart(reply, ump::PART_FORMAT_INITIALIZATION_METADATA, metadata.Data());
}

void AddPolicy(Bytes& reply, int32_t backoffMs, const Bytes& cookie)
{
  Writer policy;
  policy.Varint(1, 20000);
  policy.Varint(2, 15000);
  policy.Varint(4, static_cast<uint64_t>(backoffMs));
  policy.Bytes(7, cookie);
  AddPart(reply, ump::PART_NEXT_REQUEST_POLICY, policy.Data());
}

/*! The first reply of a two-segment video: metadata, init segments and both formats' first segment. */
Bytes FirstReply()
{
  Bytes reply;
  AddMetadata(reply, AUDIO_ITAG, 10000, 2);
  AddMetadata(reply, VIDEO_ITAG, 10000, 2);
  AddSegment(reply, 0, AUDIO_ITAG, 0, {'a', 'i'});
  AddSegment(reply, 1, VIDEO_ITAG, 0, {'v', 'i'});
  AddSegment(reply, 2, AUDIO_ITAG, 1, {'a', '1', 'x'});
  AddSegment(reply, 3, VIDEO_ITAG, 1, {'v', '1', 'y', 'z'});
  AddPolicy(reply, 100, {0xC0, 0x0C});
  return reply;
}

Bytes SecondReply()
{
  Bytes reply;
  AddSegment(reply, 0, AUDIO_ITAG, 2, {'a', '2'});
  AddSegment(reply, 1, VIDEO_ITAG, 2, {'v', '2'});
  return reply;
}

SessionConfig Config()
{
  SessionConfig config;
  config.url = "https://example.googlevideo.com/videoplayback?id=1";
  config.ustreamerConfig = {1, 2, 3};
  config.audioFormat = {AUDIO_ITAG, 11, ""};
  config.videoFormat = {VIDEO_ITAG, 22, ""};
  config.client = {3, "20.10.38"};
  return config;
}

/*! The top-level fields of a request body, by number. */
std::multimap<uint32_t, protobuf::Field> Fields(const Bytes& body)
{
  std::multimap<uint32_t, protobuf::Field> fields;
  protobuf::Reader reader(body);
  protobuf::Field field;
  while (reader.Next(field))
    fields.emplace(field.number, field);
  return fields;
}

uint64_t PlayerTime(const Bytes& body)
{
  return Fields(body).find(4)->second.value;
}

} // namespace

TEST(SabrSession, DeliversInitAndMediaSegments)
{
  FakeTransport transport;
  transport.replies = {FirstReply()};
  Session session(Config(), transport);
  RecordingSink sink;
  ASSERT_EQ(session.Fetch(sink), FetchResult::OK);
  ASSERT_EQ(sink.segments.size(), 4u);
  EXPECT_TRUE(sink.segments[0].init);
  EXPECT_EQ(sink.segments[0].format.itag, AUDIO_ITAG);
  EXPECT_EQ(sink.segments[0].data, (Bytes{'a', 'i'}));
  EXPECT_FALSE(sink.segments[3].init);
  EXPECT_EQ(sink.segments[3].format.itag, VIDEO_ITAG);
  EXPECT_EQ(sink.segments[3].sequenceNumber, 1);
  EXPECT_EQ(sink.segments[3].data, (Bytes{'v', '1', 'y', 'z'}));
  EXPECT_EQ(session.DurationMs(), 10000);
  EXPECT_EQ(session.BufferedEndMs(), 5000);
  EXPECT_EQ(session.BackoffMs(), 100);
  EXPECT_EQ(session.TargetReadaheadMs(), 20000);
  EXPECT_FALSE(session.Finished());
}

TEST(SabrSession, ReportsWhatItHoldsInTheNextRequest)
{
  FakeTransport transport;
  transport.replies = {FirstReply(), SecondReply()};
  Session session(Config(), transport);
  RecordingSink sink;
  ASSERT_EQ(session.Fetch(sink), FetchResult::OK);
  session.SetPlayerTime(1200);
  ASSERT_EQ(session.Fetch(sink), FetchResult::OK);

  EXPECT_NE(transport.urls[0].find("&rn=1&"), std::string::npos);
  EXPECT_NE(transport.urls[1].find("&rn=2&"), std::string::npos);
  const auto first = Fields(transport.bodies[0]);
  EXPECT_EQ(first.count(2), 0u);
  EXPECT_EQ(first.count(3), 0u);
  const auto second = Fields(transport.bodies[1]);
  EXPECT_EQ(second.count(2), 2u);
  EXPECT_EQ(second.count(3), 2u);
  EXPECT_EQ(PlayerTime(transport.bodies[1]), 1200u);
  const auto context = Fields(second.find(19)->second.Bytes());
  EXPECT_EQ(context.find(3)->second.Bytes(), (Bytes{0xC0, 0x0C}));
  EXPECT_TRUE(session.Finished());
  EXPECT_EQ(session.BufferedEndMs(), 10000);
}

TEST(SabrSession, DropsSegmentsAlreadyDelivered)
{
  FakeTransport transport;
  transport.replies = {FirstReply(), FirstReply()};
  Session session(Config(), transport);
  RecordingSink sink;
  ASSERT_EQ(session.Fetch(sink), FetchResult::OK);
  ASSERT_EQ(session.Fetch(sink), FetchResult::OK);
  EXPECT_EQ(sink.segments.size(), 4u);
}

TEST(SabrSession, FollowsRedirects)
{
  Bytes redirect;
  Writer message;
  message.String(1, "https://other.googlevideo.com/videoplayback?id=2");
  AddPart(redirect, ump::PART_SABR_REDIRECT, message.Data());
  FakeTransport transport;
  transport.replies = {redirect, FirstReply()};
  Session session(Config(), transport);
  RecordingSink sink;
  ASSERT_EQ(session.Fetch(sink), FetchResult::OK);
  ASSERT_EQ(session.Fetch(sink), FetchResult::OK);
  EXPECT_EQ(transport.urls[1].rfind("https://other.googlevideo.com/videoplayback?id=2&rn=2", 0),
            0u);
}

TEST(SabrSession, StopsOnSabrError)
{
  Bytes reply;
  Writer error;
  error.String(1, "sabr.malformed_config");
  error.Varint(2, 1);
  AddPart(reply, ump::PART_SABR_ERROR, error.Data());
  FakeTransport transport;
  transport.replies = {reply};
  Session session(Config(), transport);
  RecordingSink sink;
  EXPECT_EQ(session.Fetch(sink), FetchResult::FATAL);
  EXPECT_NE(session.Error().find("sabr.malformed_config"), std::string::npos);
}

TEST(SabrSession, StopsWhenAttestationIsRequired)
{
  Bytes reply;
  Writer status;
  status.Varint(1, 3);
  AddPart(reply, ump::PART_STREAM_PROTECTION_STATUS, status.Data());
  FakeTransport transport;
  transport.replies = {reply};
  Session session(Config(), transport);
  RecordingSink sink;
  EXPECT_EQ(session.Fetch(sink), FetchResult::FATAL);
  EXPECT_NE(session.Error().find("PO token"), std::string::npos);
}

TEST(SabrSession, CarriesOnWhileAttestationIsPending)
{
  Bytes reply;
  Writer status;
  status.Varint(1, 2);
  AddPart(reply, ump::PART_STREAM_PROTECTION_STATUS, status.Data());
  FakeTransport transport;
  transport.replies = {reply};
  Session session(Config(), transport);
  RecordingSink sink;
  EXPECT_EQ(session.Fetch(sink), FetchResult::OK);
}

TEST(SabrSession, RetriesWhenTheRequestFails)
{
  FakeTransport transport;
  Session session(Config(), transport);
  RecordingSink sink;
  EXPECT_EQ(session.Fetch(sink), FetchResult::RETRY);
}

TEST(SabrSession, RetriesWhenTheReplyIsCutShort)
{
  Bytes reply = FirstReply();
  reply.resize(reply.size() - 3);
  FakeTransport transport;
  transport.replies = {reply};
  Session session(Config(), transport);
  RecordingSink sink;
  EXPECT_EQ(session.Fetch(sink), FetchResult::RETRY);
}

TEST(SabrSession, RetriesOnANetworkError)
{
  FakeTransport transport;
  transport.replies = {FirstReply()};
  transport.failAtEnd = true;
  Session session(Config(), transport);
  RecordingSink sink;
  EXPECT_EQ(session.Fetch(sink), FetchResult::RETRY);
}

TEST(SabrSession, SeekingForgetsWhatIsHeld)
{
  FakeTransport transport;
  transport.replies = {FirstReply(), SecondReply()};
  Session session(Config(), transport);
  RecordingSink sink;
  ASSERT_EQ(session.Fetch(sink), FetchResult::OK);
  session.Seek(7000);
  ASSERT_EQ(session.Fetch(sink), FetchResult::OK);
  const auto second = Fields(transport.bodies[1]);
  EXPECT_EQ(second.count(3), 0u);
  EXPECT_EQ(second.count(2), 2u);
  EXPECT_EQ(PlayerTime(transport.bodies[1]), 7000u);
}

TEST(SabrSession, RefusesCompressedSegments)
{
  Bytes reply;
  Writer header;
  header.Varint(1, 0);
  header.Varint(3, AUDIO_ITAG);
  header.Varint(7, 1);
  AddPart(reply, ump::PART_MEDIA_HEADER, header.Data());
  FakeTransport transport;
  transport.replies = {reply};
  Session session(Config(), transport);
  RecordingSink sink;
  EXPECT_EQ(session.Fetch(sink), FetchResult::FATAL);
}

TEST(SabrSession, IgnoresOtherFormatsAndUnknownParts)
{
  Bytes reply;
  AddPart(reply, 67, {1, 2, 3});
  AddSegment(reply, 0, 251, 1, {'o'});
  FakeTransport transport;
  transport.replies = {reply};
  Session session(Config(), transport);
  RecordingSink sink;
  ASSERT_EQ(session.Fetch(sink), FetchResult::OK);
  EXPECT_TRUE(sink.segments.empty());
}
