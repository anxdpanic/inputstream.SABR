/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include "net/Transport.h"
#include "protobuf/Reader.h"
#include "protobuf/Writer.h"
#include "ump/PartType.h"

#include <algorithm>
#include <deque>
#include <map>
#include <memory>
#include <string>
#include <vector>

/*!
 * \file
 * \brief A scripted Transport and builders for UMP replies, for tests of the code above Session.
 */

namespace sabrtest
{

using namespace sabr;
using sabr::protobuf::Writer;
using Bytes = std::vector<uint8_t>;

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

  /*! Serves the next queued GET reply; with none left, the request fails. */
  std::unique_ptr<net::ResponseStream> Get(const std::string& url) override
  {
    getUrls.push_back(url);
    if (getReplies.empty())
      return nullptr;
    const std::string reply = getReplies.front();
    getReplies.pop_front();
    return std::make_unique<ChunkedReply>(Bytes(reply.begin(), reply.end()), false);
  }

  std::deque<Bytes> replies;
  std::vector<std::string> urls;
  std::deque<std::string> getReplies;
  std::vector<std::string> getUrls;
  std::vector<Bytes> bodies;
  bool failAtEnd = false;
};

inline Bytes UmpVarint(uint32_t value)
{
  if (value < 0x80)
    return {static_cast<uint8_t>(value)};
  return {0xF0, static_cast<uint8_t>(value), static_cast<uint8_t>(value >> 8),
          static_cast<uint8_t>(value >> 16), static_cast<uint8_t>(value >> 24)};
}

inline void AddPart(Bytes& reply, uint32_t type, const Bytes& payload)
{
  for (const Bytes& piece :
       {UmpVarint(type), UmpVarint(static_cast<uint32_t>(payload.size())), payload})
    reply.insert(reply.end(), piece.begin(), piece.end());
}

inline void AddSegment(
    Bytes& reply, uint8_t headerId, int32_t itag, int32_t number, const Bytes& data)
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

inline void AddMetadata(Bytes& reply, int32_t itag, int64_t endTimeMs, int64_t endSegment)
{
  Writer id;
  id.Varint(1, static_cast<uint64_t>(itag));
  Writer metadata;
  metadata.Message(2, id);
  metadata.Varint(3, static_cast<uint64_t>(endTimeMs));
  metadata.Varint(4, static_cast<uint64_t>(endSegment));
  AddPart(reply, ump::PART_FORMAT_INITIALIZATION_METADATA, metadata.Data());
}

inline void AddPolicy(Bytes& reply, int32_t backoffMs, const Bytes& cookie)
{
  Writer policy;
  policy.Varint(1, 20000);
  policy.Varint(2, 15000);
  policy.Varint(4, static_cast<uint64_t>(backoffMs));
  policy.Bytes(7, cookie);
  AddPart(reply, ump::PART_NEXT_REQUEST_POLICY, policy.Data());
}

/*!
 * The top-level fields of a protobuf message, by number. The fields point into the body, which must outlive
 * them.
 */
inline std::multimap<uint32_t, protobuf::Field> Fields(const Bytes& body)
{
  std::multimap<uint32_t, protobuf::Field> fields;
  protobuf::Reader reader(body);
  protobuf::Field field;
  while (reader.Next(field))
    fields.emplace(field.number, field);
  return fields;
}

} // namespace sabrtest
