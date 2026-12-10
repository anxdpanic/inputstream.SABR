/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "util/Gzip.h"

#include <gtest/gtest.h>
#include <zlib.h>

using sabr::util::Gunzip;
using Bytes = std::vector<uint8_t>;

namespace
{
/*! Gzip-compresses bytes with zlib, as a server would. */
Bytes Gzip(const Bytes& data)
{
  z_stream stream{};
  deflateInit2(&stream, Z_BEST_COMPRESSION, Z_DEFLATED, 16 + MAX_WBITS, 8, Z_DEFAULT_STRATEGY);
  Bytes out(deflateBound(&stream, static_cast<uLong>(data.size())) + 32);
  stream.next_in = const_cast<Bytef*>(data.data());
  stream.avail_in = static_cast<uInt>(data.size());
  stream.next_out = out.data();
  stream.avail_out = static_cast<uInt>(out.size());
  deflate(&stream, Z_FINISH);
  out.resize(stream.total_out);
  deflateEnd(&stream);
  return out;
}
} // namespace

TEST(Gzip, InflatesWhatWasCompressed)
{
  Bytes data(300000);
  for (size_t i = 0; i < data.size(); ++i)
    data[i] = static_cast<uint8_t>(i * 7 % 251);
  Bytes out;
  ASSERT_TRUE(Gunzip(Gzip(data), out));
  EXPECT_EQ(out, data);
}

TEST(Gzip, InflatesEmptyContent)
{
  Bytes out{1, 2, 3};
  ASSERT_TRUE(Gunzip(Gzip({}), out));
  EXPECT_TRUE(out.empty());
}

TEST(Gzip, RejectsATruncatedStream)
{
  Bytes compressed = Gzip(Bytes(1000, 'x'));
  compressed.resize(compressed.size() / 2);
  Bytes out;
  EXPECT_FALSE(Gunzip(compressed, out));
}

TEST(Gzip, RejectsDataThatIsntGzip)
{
  Bytes out;
  EXPECT_FALSE(Gunzip({'n', 'o', 't', ' ', 'g', 'z'}, out));
}
