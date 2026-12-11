/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "ErrorMessage.h"

#include <kodi/AddonBase.h>

namespace sabr
{

uint32_t MessageId(ErrorKind kind)
{
  switch (kind)
  {
    case ErrorKind::NONE:
      return 0;
    case ErrorKind::NO_ADDRESS:
      return 30000;
    case ErrorKind::PROPERTY_MISSING:
      return 30001;
    case ErrorKind::PROPERTY_MALFORMED:
      return 30002;
    case ErrorKind::REQUEST_FAILED:
      return 30003;
    case ErrorKind::REPLY_CUT_SHORT:
      return 30004;
    case ErrorKind::MALFORMED_REPLY:
      return 30005;
    case ErrorKind::COMPRESSED_SEGMENTS:
      return 30006;
    case ErrorKind::SERVER_REFUSED:
      return 30007;
    case ErrorKind::PO_TOKEN_REQUIRED:
      return 30008;
    case ErrorKind::RELOAD_REQUIRED:
      return 30009;
    case ErrorKind::UNREADABLE_SEGMENT:
      return 30010;
    case ErrorKind::TRACKS_TIMEOUT:
      return 30011;
    case ErrorKind::VIDEO_CODEC_UNSUPPORTED:
      return 30012;
    case ErrorKind::AUDIO_CODEC_UNSUPPORTED:
      return 30013;
    case ErrorKind::N_UNSOLVED:
      return 30014;
  }
  return 0;
}

std::string LocalizedMessage(const Error& error)
{
  std::string text = kodi::addon::GetLocalizedString(MessageId(error.kind));
  if (text.empty())
    return Describe(error);
  const size_t slot = text.find("%s");
  if (slot != std::string::npos)
    text.replace(slot, 2, error.detail);
  return text;
}

} // namespace sabr
