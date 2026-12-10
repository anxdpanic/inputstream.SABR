/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "KodiTransport.h"

#include "util/Base64.h"

#include <kodi/Filesystem.h>
#include <kodi/General.h>

namespace sabr
{

namespace
{

/*! A response body read through an open Kodi file. */
class KodiResponse : public net::ResponseStream
{
public:
  explicit KodiResponse(std::unique_ptr<kodi::vfs::CFile> file) : m_file(std::move(file)) {}

  int Read(uint8_t* buffer, size_t size) override
  {
    return static_cast<int>(m_file->Read(buffer, size));
  }

private:
  std::unique_ptr<kodi::vfs::CFile> m_file;
};

void AddRequestOptions(kodi::vfs::CFile& file,
                       const std::vector<uint8_t>& body,
                       const std::string& userAgent)
{
  file.CURLAddOption(ADDON_CURL_OPTION_PROTOCOL, "postdata", util::EncodeBase64(body));
  file.CURLAddOption(ADDON_CURL_OPTION_PROTOCOL, "seekable", "0");
  file.CURLAddOption(ADDON_CURL_OPTION_PROTOCOL, "acceptencoding", "identity");
  file.CURLAddOption(ADDON_CURL_OPTION_HEADER, "Content-Type", "application/x-protobuf");
  if (!userAgent.empty())
    file.CURLAddOption(ADDON_CURL_OPTION_PROTOCOL, "user-agent", userAgent);
}

} // namespace

std::unique_ptr<net::ResponseStream> KodiTransport::Post(const std::string& url,
                                                         const std::vector<uint8_t>& body)
{
  auto file = std::make_unique<kodi::vfs::CFile>();
  if (!file->CURLCreate(url))
    return nullptr;
  AddRequestOptions(*file, body, m_userAgent);
  if (!file->CURLOpen(ADDON_READ_CHUNKED | ADDON_READ_NO_CACHE))
  {
    kodi::Log(ADDON_LOG_ERROR, "inputstream.sabr: the SABR request failed");
    return nullptr;
  }
  return std::make_unique<KodiResponse>(std::move(file));
}

std::unique_ptr<net::ResponseStream> KodiTransport::Get(const std::string& url)
{
  auto file = std::make_unique<kodi::vfs::CFile>();
  if (!file->CURLCreate(url))
    return nullptr;
  file->CURLAddOption(ADDON_CURL_OPTION_PROTOCOL, "seekable", "0");
  if (!file->CURLOpen(ADDON_READ_NO_CACHE))
  {
    kodi::Log(ADDON_LOG_ERROR, "inputstream.sabr: the reload request failed");
    return nullptr;
  }
  return std::make_unique<KodiResponse>(std::move(file));
}

} // namespace sabr
