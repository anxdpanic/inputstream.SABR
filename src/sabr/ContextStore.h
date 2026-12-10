/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include "Messages.h"
#include "Request.h"

#include <cstdint>
#include <map>
#include <vector>

namespace sabr
{

/*!
 * \brief The SABR contexts the server asked the player to keep, and which of them to send back.
 *
 * SABR_CONTEXT_UPDATE stores a value (unless the server said to keep an existing one); whether it is sent
 * starts from its send-by-default flag, and SABR_CONTEXT_SENDING_POLICY starts, stops or discards types.
 * Values held but not sent are reported by type, as the server expects.
 */
class ContextStore
{
public:
  void Update(const SabrContextUpdate& update);
  void ApplyPolicy(const SabrContextSendingPolicy& policy);

  /*! \brief The contexts to send in the next request. */
  std::vector<SabrContext> ToSend() const;

  /*! \brief The types of contexts held but not sent. */
  std::vector<int32_t> Unsent() const;

private:
  struct Entry
  {
    std::vector<uint8_t> value;
    bool send = false;
  };

  void SetSending(const std::vector<int32_t>& types, bool send);

  std::map<int32_t, Entry> m_entries;
};

} // namespace sabr
