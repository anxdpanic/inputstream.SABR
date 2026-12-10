/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "sabr/ContextStore.h"

#include <gtest/gtest.h>

using namespace sabr;
using Bytes = std::vector<uint8_t>;

namespace
{
SabrContextUpdate Update(int32_t type, Bytes value, bool sendByDefault, int32_t writePolicy = 0)
{
  SabrContextUpdate update;
  update.type = type;
  update.value = std::move(value);
  update.sendByDefault = sendByDefault;
  update.writePolicy = writePolicy;
  return update;
}
} // namespace

TEST(SabrContextStore, SendsContextsSentByDefault)
{
  ContextStore store;
  store.Update(Update(5, {1}, true));
  store.Update(Update(6, {2}, false));
  const auto sent = store.ToSend();
  ASSERT_EQ(sent.size(), 1u);
  EXPECT_EQ(sent[0].type, 5);
  EXPECT_EQ(sent[0].value, (Bytes{1}));
  EXPECT_EQ(store.Unsent(), (std::vector<int32_t>{6}));
}

TEST(SabrContextStore, OverwritesByDefault)
{
  ContextStore store;
  store.Update(Update(5, {1}, true));
  store.Update(Update(5, {2}, true));
  EXPECT_EQ(store.ToSend()[0].value, (Bytes{2}));
}

TEST(SabrContextStore, KeepsExistingWhenAsked)
{
  ContextStore store;
  store.Update(Update(5, {1}, true));
  store.Update(Update(5, {2}, true, 2));
  EXPECT_EQ(store.ToSend()[0].value, (Bytes{1}));
}

TEST(SabrContextStore, StartsAndStopsSending)
{
  ContextStore store;
  store.Update(Update(5, {1}, false));
  store.Update(Update(6, {2}, true));
  SabrContextSendingPolicy policy;
  policy.startPolicy = {5};
  policy.stopPolicy = {6};
  store.ApplyPolicy(policy);
  const auto sent = store.ToSend();
  ASSERT_EQ(sent.size(), 1u);
  EXPECT_EQ(sent[0].type, 5);
  EXPECT_EQ(store.Unsent(), (std::vector<int32_t>{6}));
}

TEST(SabrContextStore, DiscardsContexts)
{
  ContextStore store;
  store.Update(Update(5, {1}, true));
  SabrContextSendingPolicy policy;
  policy.discardPolicy = {5};
  store.ApplyPolicy(policy);
  EXPECT_TRUE(store.ToSend().empty());
  EXPECT_TRUE(store.Unsent().empty());
}

TEST(SabrContextStore, IgnoresPolicyForUnknownTypes)
{
  ContextStore store;
  SabrContextSendingPolicy policy;
  policy.startPolicy = {9};
  store.ApplyPolicy(policy);
  EXPECT_TRUE(store.ToSend().empty());
}
