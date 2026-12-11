/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include <string>

namespace sabr
{

/*!
 * \brief Why playback can't start or go on.
 *
 * Each kind is one message the viewer can be shown; the Kodi side turns it into the viewer's language.
 */
enum class ErrorKind
{
  NONE,
  NO_ADDRESS,
  PROPERTY_MISSING,
  PROPERTY_MALFORMED,
  REQUEST_FAILED,
  REPLY_CUT_SHORT,
  MALFORMED_REPLY,
  COMPRESSED_SEGMENTS,
  SERVER_REFUSED,
  PO_TOKEN_REQUIRED,
  RELOAD_REQUIRED,
  UNREADABLE_SEGMENT,
  TRACKS_TIMEOUT,
  VIDEO_CODEC_UNSUPPORTED,
  AUDIO_CODEC_UNSUPPORTED,
  N_UNSOLVED,
};

/*!
 * \brief An error's kind and the one detail its message names, if any: the property (PROPERTY_*), the
 *        part that couldn't be read (MALFORMED_REPLY), YouTube's error type and code (SERVER_REFUSED), or the
 *        segment (UNREADABLE_SEGMENT).
 */
struct Error
{
  ErrorKind kind = ErrorKind::NONE;
  std::string detail;

  bool IsSet() const { return kind != ErrorKind::NONE; }
};

/*! \brief The error in English, for the log. */
std::string Describe(const Error& error);

} // namespace sabr
