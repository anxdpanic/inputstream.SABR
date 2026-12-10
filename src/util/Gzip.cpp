/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "Gzip.h"

#include <zlib.h>

namespace sabr::util
{

namespace
{

// windowBits for inflateInit2: the largest window, with a gzip header and trailer.
constexpr int GZIP_WINDOW_BITS = 16 + MAX_WBITS;
constexpr size_t CHUNK = 64 * 1024;

/*! Inflates the whole input into `out`; false on corrupt data or an input that ends early. */
bool InflateAll(z_stream& stream, std::vector<uint8_t>& out)
{
  int status = Z_OK;
  uint8_t buffer[CHUNK];
  while (status == Z_OK)
  {
    stream.next_out = buffer;
    stream.avail_out = CHUNK;
    status = inflate(&stream, Z_NO_FLUSH);
    if (status != Z_OK && status != Z_STREAM_END)
      return false;
    out.insert(out.end(), buffer, buffer + (CHUNK - stream.avail_out));
    if (status == Z_OK && stream.avail_in == 0 && stream.avail_out != 0)
      return false;
  }
  return true;
}

} // namespace

bool Gunzip(const std::vector<uint8_t>& compressed, std::vector<uint8_t>& out)
{
  out.clear();
  z_stream stream{};
  if (inflateInit2(&stream, GZIP_WINDOW_BITS) != Z_OK)
    return false;
  stream.next_in = const_cast<Bytef*>(compressed.data());
  stream.avail_in = static_cast<uInt>(compressed.size());
  const bool ok = InflateAll(stream, out);
  inflateEnd(&stream);
  return ok;
}

} // namespace sabr::util
