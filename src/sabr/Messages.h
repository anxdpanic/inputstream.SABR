/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include <cstdint>
#include <string>
#include <vector>

/*!
 * \file
 * \brief The SABR messages a reply carries, decoded from their UMP parts' protobuf payloads.
 *
 * Field numbers follow the public googlevideo protocol definitions. Each struct keeps only the fields
 * the add-on uses; the rest are skipped while decoding. Every Decode function returns false when the
 * payload isn't a well-formed protobuf message, and leaves fields the message doesn't carry at their
 * defaults.
 */

namespace sabr
{

/*! \brief Names one format of a video: its itag, last-modified time and extra tags. */
struct FormatId
{
  int32_t itag = 0;
  uint64_t lastModified = 0;
  std::string xtags;

  bool operator==(const FormatId& other) const;
  bool operator!=(const FormatId& other) const { return !(*this == other); }
};

/*! \brief A span of media time in ticks of a timescale. */
struct TimeRange
{
  int64_t startTicks = 0;
  int64_t durationTicks = 0;
  int32_t timescale = 0;
};

/*! \brief MEDIA_HEADER: describes the segment whose bytes follow in MEDIA parts with the same header id. */
struct MediaHeader
{
  uint32_t headerId = 0;
  std::string videoId;
  int32_t itag = 0;
  uint64_t lastModified = 0;
  std::string xtags;
  int32_t compression = 0;
  bool isInitSegment = false;
  int32_t sequenceNumber = 0;
  int64_t startMs = 0;
  int64_t durationMs = 0;
  FormatId formatId;
  int64_t contentLength = 0;
  TimeRange timeRange;
  /*! Where in the segment these bytes start, when the server resumes a segment cut off before. */
  int64_t offsetFromStartOfSegment = 0;
  /*! How many bytes of the segment follow, when it is a resumed part. */
  int64_t partialBytesToReturn = 0;

  /*!
   * \brief Where the segment starts, in milliseconds: start_ms when the server sent it, otherwise from
   *        the time range (YouTube's replies carry only the time range).
   */
  int64_t SegmentStartMs() const;

  /*! \brief How long the segment lasts, in milliseconds, preferring duration_ms like SegmentStartMs(). */
  int64_t SegmentDurationMs() const;
};

/*! \brief FORMAT_INITIALIZATION_METADATA: what a format is and how long it runs. */
struct FormatInitializationMetadata
{
  std::string videoId;
  FormatId formatId;
  int64_t endTimeMs = 0;
  int64_t endSegmentNumber = 0;
  std::string mimeType;
};

/*! \brief NEXT_REQUEST_POLICY: how far ahead to buffer, when to ask again, and the cookie to send back. */
struct NextRequestPolicy
{
  int32_t targetAudioReadaheadMs = 0;
  int32_t targetVideoReadaheadMs = 0;
  int32_t backoffTimeMs = 0;
  std::vector<uint8_t> playbackCookie;
};

/*! \brief SABR_REDIRECT: the address to send this and later requests to instead. */
struct SabrRedirect
{
  std::string url;
};

/*! \brief SABR_ERROR: the server refused the request. */
struct SabrError
{
  std::string type;
  int32_t code = 0;
};

/*!
 * \brief LIVE_METADATA: where a live stream is. Times are media times in milliseconds, the times its
 *        segments carry; the seekable window is the DVR window a viewer can move in.
 */
struct LiveMetadata
{
  int64_t headSequenceNumber = 0;
  /*! The newest segment's time. */
  int64_t headTimeMs = 0;
  /*! The wall clock (Unix milliseconds) when the head was produced. */
  int64_t wallTimeMs = 0;
  int64_t minSeekableMs = 0;
  int64_t maxSeekableMs = 0;
  /*! The broadcast has ended; what was streamed stays playable for a while. */
  bool postLiveDvr = false;
};

/*! \brief SABR_SEEK: the server moved playback to another time. */
struct SabrSeek
{
  int64_t seekMediaTime = 0;
  int32_t timescale = 0;
  /*! Why the server moved playback (misc.SeekSource); 0 when it doesn't say. */
  int32_t source = 0;

  /*! \brief The seek target in milliseconds, or 0 without a timescale. */
  int64_t TimeMs() const;
};

/*!
 * \brief RELOAD_PLAYER_RESPONSE: the server wants a fresh player response. `token` (its
 *        reloadPlaybackParams) goes into that player request, when there is one.
 */
struct ReloadPlayerResponse
{
  std::string token;
};

/*! \brief STREAM_PROTECTION_STATUS: 1 fine, 2 attestation pending, 3 attestation (a PO token) required. */
struct StreamProtectionStatus
{
  int32_t status = 0;
  int32_t maxRetries = 0;
};

/*! \brief SABR_CONTEXT_UPDATE: a context value the server wants sent back in later requests. */
struct SabrContextUpdate
{
  int32_t type = 0;
  int32_t scope = 0;
  std::vector<uint8_t> value;
  bool sendByDefault = false;
  int32_t writePolicy = 0;
};

/*! \brief SABR_CONTEXT_SENDING_POLICY: which context types to start, stop sending, or forget. */
struct SabrContextSendingPolicy
{
  std::vector<int32_t> startPolicy;
  std::vector<int32_t> stopPolicy;
  std::vector<int32_t> discardPolicy;
};

/*! \brief A MEDIA part: the header id it belongs to, and where its media bytes start in the payload. */
struct MediaChunk
{
  uint32_t headerId = 0;
  size_t dataOffset = 0;
};

bool DecodeMediaHeader(const std::vector<uint8_t>& payload, MediaHeader& header);
bool DecodeFormatInitializationMetadata(const std::vector<uint8_t>& payload,
                                        FormatInitializationMetadata& metadata);
bool DecodeNextRequestPolicy(const std::vector<uint8_t>& payload, NextRequestPolicy& policy);
bool DecodeSabrRedirect(const std::vector<uint8_t>& payload, SabrRedirect& redirect);
bool DecodeSabrError(const std::vector<uint8_t>& payload, SabrError& error);
bool DecodeLiveMetadata(const std::vector<uint8_t>& payload, LiveMetadata& live);
bool DecodeSabrSeek(const std::vector<uint8_t>& payload, SabrSeek& seek);
bool DecodeReloadPlayerResponse(const std::vector<uint8_t>& payload, ReloadPlayerResponse& reload);
bool DecodeStreamProtectionStatus(const std::vector<uint8_t>& payload,
                                  StreamProtectionStatus& status);
bool DecodeSabrContextUpdate(const std::vector<uint8_t>& payload, SabrContextUpdate& update);
bool DecodeSabrContextSendingPolicy(const std::vector<uint8_t>& payload,
                                    SabrContextSendingPolicy& policy);

/*!
 * \brief Reads the header id a MEDIA or MEDIA_END part starts with (a UMP varint).
 * \return false when the payload is empty or too short for its varint.
 */
bool DecodeMediaChunk(const std::vector<uint8_t>& payload, MediaChunk& chunk);

} // namespace sabr
