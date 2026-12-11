/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "NParam.h"

#include <algorithm>

namespace sabr::util
{

namespace
{

/*! Where an `n` value sits in an address: its offset and length. */
struct Span
{
  size_t offset = std::string_view::npos;
  size_t length = 0;
};

/*! The span of the query's `n=` value: after `?n=` or `&n=`, up to the next `&` or `#`. */
Span QuerySpan(std::string_view url)
{
  const size_t question = url.find('?');
  if (question == std::string_view::npos)
    return {};
  const size_t queryEnd = url.find('#', question);
  for (size_t at = question; at < queryEnd && at != std::string_view::npos;
       at = url.find('&', at + 1))
  {
    if (url.compare(at + 1, 2, "n=") != 0)
      continue;
    const size_t start = at + 3;
    const size_t end = std::min(url.find('&', start), queryEnd);
    return {start, std::min(end, url.size()) - start};
  }
  return {};
}

/*! The span of a `/n/<value>` path segment's value, before any query. */
Span PathSpan(std::string_view url)
{
  const std::string_view path = url.substr(0, url.find_first_of("?#"));
  const size_t at = path.find("/n/");
  if (at == std::string_view::npos)
    return {};
  const size_t start = at + 3;
  const size_t end = std::min(path.find('/', start), path.size());
  return {start, end - start};
}

/*! Where the address's `n` value is: the query's, else the path's. */
Span NSpan(std::string_view url)
{
  const Span query = QuerySpan(url);
  return query.offset != std::string_view::npos ? query : PathSpan(url);
}

} // namespace

std::string NOf(std::string_view url)
{
  const Span span = NSpan(url);
  if (span.offset == std::string_view::npos)
    return {};
  return std::string(url.substr(span.offset, span.length));
}

std::string WithN(std::string_view url, std::string_view value)
{
  const Span span = NSpan(url);
  std::string out(url);
  if (span.offset != std::string_view::npos)
    out.replace(span.offset, span.length, value);
  return out;
}

} // namespace sabr::util
