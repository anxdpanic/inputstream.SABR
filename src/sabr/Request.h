/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include "Messages.h"

#include <cstdint>
#include <string>
#include <vector>

namespace sabr
{

/*! \brief The tracks a request asks for (ClientAbrState.enabled_track_types_bitfield). */
enum TrackTypes : int32_t
{
  TRACKS_AUDIO_AND_VIDEO = 0,
  TRACKS_AUDIO = 1,
  TRACKS_VIDEO = 2,
};

/*! \brief Media of one format the player already holds, so the server sends what comes after it. */
struct BufferedRange
{
  FormatId formatId;
  int64_t startTimeMs = 0;
  int64_t durationMs = 0;
  int32_t startSegmentIndex = 0;
  int32_t endSegmentIndex = 0;
  TimeRange timeRange;
};

/*! \brief A segment a reply was cut off in, and how much of it the player holds, so it can resume. */
struct PartialSegment
{
  FormatId formatId;
  int32_t sequenceNumber = 0;
  TimeRange timeRange;
  int64_t offset = 0;
};

/*! \brief The InnerTube client the stream address was issued to. */
struct ClientInfo
{
  int32_t clientName = 0;
  std::string clientVersion;
};

/*! \brief A context value the server asked to have sent back (from SABR_CONTEXT_UPDATE). */
struct SabrContext
{
  int32_t type = 0;
  std::vector<uint8_t> value;
};

/*! \brief Everything one VideoPlaybackAbrRequest says. */
struct AbrRequest
{
  int64_t playerTimeMs = 0;
  int32_t viewportWidth = 1920;
  int32_t viewportHeight = 1080;
  /*! The player's bandwidth estimate in bytes per second; left out when 0. */
  uint64_t bandwidthEstimate = 0;
  /*! The height the player has settled on; left out when 0. */
  int32_t stickyResolution = 0;
  /*! The audio track playing, YouTube's track id (e.g. "en.4"); left out when empty. */
  std::string audioTrackId;
  TrackTypes enabledTracks = TRACKS_AUDIO_AND_VIDEO;
  std::vector<uint8_t> ustreamerConfig;
  std::vector<FormatId> initializedFormats;
  std::vector<BufferedRange> bufferedRanges;
  std::vector<PartialSegment> partialSegments;
  std::vector<FormatId> audioFormats;
  std::vector<FormatId> videoFormats;
  ClientInfo client;
  std::vector<uint8_t> poToken;
  std::vector<uint8_t> playbackCookie;
  std::vector<SabrContext> contexts;
  std::vector<int32_t> unsentContextTypes;
};

/*!
 * \brief Encodes a VideoPlaybackAbrRequest, the protobuf body POSTed to a SABR address.
 *
 * Field numbers follow the public googlevideo protocol definitions. Empty optional values (PO token,
 * playback cookie, lists) are left out.
 */
std::vector<uint8_t> EncodeAbrRequest(const AbrRequest& request);

} // namespace sabr
