// Copyright 2026 朱旭. All rights reserved.

#include "src/service/waitlist_service.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>
#include "src/domain/text_util.h"
#include "src/service/audit_notify.h"

namespace ticket {
namespace {

const int64_t kStopBeforeStart = 2 * 3600;  // REQ-017：开始前 2 小时停止递补
const int64_t kPromotePayWindow = 30 * 60;  // 被递补者 30 分钟内支付
const int kMaxActive = 3;                     // 最多同时 3 条有效候补

std::string PhoneTail(const std::string& phone) {
  if (phone.size() <= 4) return phone;
  return phone.substr(phone.size() - 4);
}

}  // namespace

Result WaitlistService::Join(int user_id, int ticket_type_id) {
  TicketType* type = core_.store.FindTicketType(ticket_type_id);
  if (type == nullptr) return Result::Fail("票种不存在");
  Session* session = core_.store.FindSession(type->session_id);
  Activity* activity = core_.store.FindActivity(type->activity_id);
  if (session == nullptr || activity == nullptr) return Result::Fail("场次不存在");
  if (activity->status != ActivityStatus::kPublished) {
    return Result::Fail("活动当前不可候补");
  }
  if (type->status == TicketTypeStatus::kStopped) {
    return Result::Fail("该票种已停售，候补暂停");
  }
  if (type->Available() > 0) {
    return Result::Fail("该票种仍有票，可直接购买");
  }
  int64_t now = core_.clock.Now();
  if (now >= session->start_time - kStopBeforeStart) {
    return Result::Fail("场次开始前 2 小时已停止候补");
  }
  if (HasActive(user_id, ticket_type_id)) {
    return Result::Fail("已在该票种候补中");
  }
  if (ActiveCount(user_id) >= kMaxActive) {
    return Result::Fail("最多同时保留 3 条有效候补");
  }
  WaitlistEntry w;
  w.id = core_.store.next_waitlist_id++;
  w.user_id = user_id;
  w.session_id = type->session_id;
  w.ticket_type_id = ticket_type_id;
  w.joined_at = now;
  w.status = WaitlistStatus::kWaiting;
  core_.store.waitlist.push_back(w);
  audit::Write(core_, user_id, Role::kParticipant, "加入候补", "候补",
               IntToStr(w.id), "", "候补中", "成功", type->name);
  core_.store.dirty = true;
  return Result::Ok("已加入候补，当前排在第 " +
                    IntToStr(QueuePosition(w.id)) + " 位");
}

Result WaitlistService::Cancel(int waitlist_id, int user_id) {
  WaitlistEntry* w = core_.store.FindWaitlist(waitlist_id);
  if (w == nullptr) return Result::Fail("候补记录不存在");
  if (w->user_id != user_id) return Result::Fail("无权限操作他人的候补");
  if (w->status != WaitlistStatus::kWaiting) {
    return Result::Fail("当前候补状态不可取消");
  }
  w->status = WaitlistStatus::kCancelled;
  audit::Write(core_, user_id, Role::kParticipant, "取消候补", "候补",
               IntToStr(w->id), "候补中", "已取消", "成功", "用户取消");
  core_.store.dirty = true;
  return Result::Ok("已取消候补，取消后重新加入需排到队尾");
}

int WaitlistService::PromoteFor(int ticket_type_id) {
  TicketType* type = core_.store.FindTicketType(ticket_type_id);
  if (type == nullptr) return 0;
  Session* session = core_.store.FindSession(type->session_id);
  if (session == nullptr) return 0;
  int64_t now = core_.clock.Now();
  if (now >= session->start_time - kStopBeforeStart) return 0;
  if (type->status == TicketTypeStatus::kStopped) return 0;

  int promoted = 0;
  while (type->Available() > 0) {
    WaitlistEntry* head = nullptr;
    for (auto& w : core_.store.waitlist) {
      if (w.ticket_type_id != ticket_type_id) continue;
      if (w.status != WaitlistStatus::kWaiting) continue;
      if (head == nullptr || w.joined_at < head->joined_at) head = &w;
    }
    if (head == nullptr) break;

    const User* user = core_.store.FindUser(head->user_id);
    if (user == nullptr) {
      head->status = WaitlistStatus::kExpired;
      continue;
    }
    AttendeeInput person;
    person.name = user->name;
    person.id_tail = PhoneTail(user->phone);
    std::vector<AttendeeInput> people = {person};
    OrderOutcome outcome = trade_.CreateOrder(
        head->user_id, ticket_type_id, 1, people,
        "WL-" + IntToStr(head->id) + "-" + LlToStr(now));
    if (!outcome.ok) {
      head->status = WaitlistStatus::kExpired;
      continue;
    }
    head->status = WaitlistStatus::kPromoted;
    head->pay_deadline = now + kPromotePayWindow;
    head->promoted_order_no = outcome.order->order_no;
    notify::Send(core_, head->user_id, "候补递补",
                 "您候补的票种已释放库存，请在 30 分钟内完成支付（订单 " +
                     outcome.order->order_no + "）。");
    audit::Write(core_, head->user_id, Role::kParticipant, "候补递补", "候补",
                 IntToStr(head->id), "候补中", "已递补", "成功",
                 "生成待支付订单 " + outcome.order->order_no);
    ++promoted;
  }
  core_.store.dirty = true;
  return promoted;
}

int WaitlistService::ExpireOverdue() {
  int64_t now = core_.clock.Now();
  int count = 0;
  for (auto& w : core_.store.waitlist) {
    if (w.status != WaitlistStatus::kPromoted) continue;
    if (w.pay_deadline == 0 || now <= w.pay_deadline) continue;
    Order* order = core_.store.FindOrderByNo(w.promoted_order_no);
    if (order != nullptr && order->status == OrderStatus::kPendingPay) {
      trade_.CancelOrder(order->order_no, false);
    }
    w.status = WaitlistStatus::kExpired;
    ++count;
    audit::Write(core_, w.user_id, Role::kParticipant, "候补失效", "候补",
                 IntToStr(w.id), "已递补", "已失效", "成功", "超过 30 分钟未支付");
    PromoteFor(w.ticket_type_id);
  }
  core_.store.dirty = true;
  return count;
}

std::vector<WaitlistEntry*> WaitlistService::OfUser(int user_id) {
  std::vector<WaitlistEntry*> out;
  for (auto& w : core_.store.waitlist) {
    if (w.user_id == user_id) out.push_back(&w);
  }
  std::sort(out.begin(), out.end(), [](const WaitlistEntry* a,
                                       const WaitlistEntry* b) {
    return a->joined_at > b->joined_at;
  });
  return out;
}

bool WaitlistService::HasActive(int user_id, int ticket_type_id) const {
  for (const auto& w : core_.store.waitlist) {
    if (w.user_id == user_id && w.ticket_type_id == ticket_type_id &&
        w.status == WaitlistStatus::kWaiting) {
      return true;
    }
  }
  return false;
}

int WaitlistService::QueuePosition(int waitlist_id) const {
  const WaitlistEntry* target = nullptr;
  for (const auto& w : core_.store.waitlist) {
    if (w.id == waitlist_id) target = &w;
  }
  if (target == nullptr) return 0;
  int pos = 1;
  for (const auto& w : core_.store.waitlist) {
    if (w.ticket_type_id != target->ticket_type_id) continue;
    if (w.status != WaitlistStatus::kWaiting) continue;
    if (w.joined_at < target->joined_at) ++pos;
  }
  return pos;
}

int WaitlistService::ActiveCount(int user_id) const {
  int count = 0;
  for (const auto& w : core_.store.waitlist) {
    if (w.user_id == user_id && w.status == WaitlistStatus::kWaiting) ++count;
  }
  return count;
}

}  // namespace ticket
