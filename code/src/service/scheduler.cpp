// Copyright 2026 朱旭. All rights reserved.

#include "service/scheduler.h"

#include <string>
#include <vector>
#include "domain/text_util.h"

namespace ticket {
namespace {
const long long kSessionDuration = 3 * 3600;
}  // namespace

int Scheduler::Tick() {
  int handled = 0;
  handled += CancelExpiredOrders();
  handled += waitlist_.ExpireOverdue();
  long long now = core_.clock.Now();
  activity_.RefreshSessionStates(now);
  for (auto& t : core_.store.ticket_types) {
    inventory_.RefreshStatus(&t, now);
  }
  handled += checkin_.MarkAbsent();
  handled += EndFinishedActivities();
  for (auto& w : core_.store.waitlist) {
    if (w.status == WaitlistStatus::kWaiting) {
      waitlist_.PromoteFor(w.ticket_type_id);
    }
  }
  if (handled > 0) core_.store.dirty = true;
  return handled;
}

int Scheduler::CancelExpiredOrders() {
  long long now = core_.clock.Now();
  int count = 0;
  std::vector<std::string> to_cancel;
  for (const auto& o : core_.store.orders) {
    if (o.status == OrderStatus::kPendingPay && now > o.expire_at) {
      to_cancel.push_back(o.order_no);
    }
  }
  for (const auto& order_no : to_cancel) {
    Result r = trade_.CancelOrder(order_no, false);
    if (r.ok) ++count;
  }
  return count;
}

int Scheduler::EndFinishedActivities() {
  long long now = core_.clock.Now();
  int count = 0;
  for (auto& a : core_.store.activities) {
    if (a.status != ActivityStatus::kPublished) continue;
    auto sessions = core_.store.SessionsOf(a.id);
    if (sessions.empty()) continue;
    bool all_ended = true;
    for (const auto* s : sessions) {
      if (s->status == SessionStatus::kCancelled) continue;
      if (now < s->start_time + kSessionDuration) all_ended = false;
    }
    if (all_ended) {
      a.status = ActivityStatus::kEnded;
      ++count;
    }
  }
  return count;
}

}  // namespace ticket
