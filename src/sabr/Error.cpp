/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "Error.h"

namespace sabr
{

namespace
{

/*! The English text of a kind, with %s where the detail goes. */
const char* Template(ErrorKind kind)
{
  switch (kind)
  {
    case ErrorKind::NONE:
      return "no error";
    case ErrorKind::NO_ADDRESS:
      return "no SABR address";
    case ErrorKind::PROPERTY_MISSING:
      return "missing %s";
    case ErrorKind::PROPERTY_MALFORMED:
      return "%s is malformed";
    case ErrorKind::REQUEST_FAILED:
      return "the SABR request failed";
    case ErrorKind::REPLY_CUT_SHORT:
      return "the SABR reply was cut short";
    case ErrorKind::MALFORMED_REPLY:
      return "a SABR %s was malformed";
    case ErrorKind::COMPRESSED_SEGMENTS:
      return "compressed SABR segments aren't supported";
    case ErrorKind::SERVER_REFUSED:
      return "YouTube refused the SABR request: %s";
    case ErrorKind::PO_TOKEN_REQUIRED:
      return "YouTube wants a PO token for this stream";
    case ErrorKind::RELOAD_REQUIRED:
      return "YouTube asked for a new player response";
    case ErrorKind::UNREADABLE_SEGMENT:
      return "%s couldn't be read";
    case ErrorKind::TRACKS_TIMEOUT:
      return "the streams' init segments didn't arrive in time";
    case ErrorKind::VIDEO_CODEC_UNSUPPORTED:
      return "the video format's codec isn't supported";
    case ErrorKind::AUDIO_CODEC_UNSUPPORTED:
      return "the audio format's codec isn't supported";
    case ErrorKind::N_UNSOLVED:
      return "the address's n couldn't be solved: %s";
  }
  return "unknown error";
}

} // namespace

std::string Describe(const Error& error)
{
  std::string text = Template(error.kind);
  const size_t slot = text.find("%s");
  if (slot != std::string::npos)
    text.replace(slot, 2, error.detail);
  return text;
}

} // namespace sabr
