/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "ContextStore.h"

namespace sabr
{

namespace
{
constexpr int32_t WRITE_POLICY_KEEP_EXISTING = 2;
} // namespace

void ContextStore::Update(const SabrContextUpdate& update)
{
  const auto existing = m_entries.find(update.type);
  if (existing != m_entries.end() && update.writePolicy == WRITE_POLICY_KEEP_EXISTING)
    return;
  m_entries[update.type] = Entry{update.value, update.sendByDefault};
}

void ContextStore::ApplyPolicy(const SabrContextSendingPolicy& policy)
{
  SetSending(policy.startPolicy, true);
  SetSending(policy.stopPolicy, false);
  for (int32_t type : policy.discardPolicy)
    m_entries.erase(type);
}

std::vector<SabrContext> ContextStore::ToSend() const
{
  std::vector<SabrContext> contexts;
  for (const auto& [type, entry] : m_entries)
  {
    if (entry.send)
      contexts.push_back(SabrContext{type, entry.value});
  }
  return contexts;
}

std::vector<int32_t> ContextStore::Unsent() const
{
  std::vector<int32_t> types;
  for (const auto& [type, entry] : m_entries)
  {
    if (!entry.send)
      types.push_back(type);
  }
  return types;
}

void ContextStore::SetSending(const std::vector<int32_t>& types, bool send)
{
  for (int32_t type : types)
  {
    const auto entry = m_entries.find(type);
    if (entry != m_entries.end())
      entry->second.send = send;
  }
}

} // namespace sabr
