// Copyright 2026 朱旭. All rights reserved.

#include "src/service/refund_service.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>
#include "src/domain/text_util.h"
#include "src/service/audit_notify.h"

namespace ticket {
namespace {

const int64_t kRefundCutoff = 24 * 3600;  // REQ-018：开始前 24 小时

bool HasActiveTicketInSession(const Store& store, int user_id, int session_id) {
  for (const auto& o : store.orders) {
    if (o.user_id != user_id || o.session_id != session_id) continue;
    if (o.status == OrderStatus::kIssued || o.status == OrderStatus::kUsed) {
      return true;
    }
  }
  return false;
}

}  // namespace

Result RefundService::Request(const std::string& ticket_no, int user_id,
                              const std::string& reason) {
  Ticket* ticket = core_.store.FindTicket(ticket_no);
  if (ticket == nullptr) return Result::Fail("票不存在");
  if (ticket->status != TicketStatus::kIssued) {
    return Result::Fail("只有未使用的有效票可以申请退票");
  }
  Order* order = core_.store.FindOrder(ticket->order_id);
  if (order == nullptr) return Result::Fail("订单不存在");
  if (order->user_id != user_id) {
    return Result::Fail("无权限：只能退自己订单中的票");
  }
  Session* session = core_.store.FindSession(ticket->session_id);
  if (session == nullptr) return Result::Fail("场次不存在");
  int64_t now = core_.clock.Now();
  if (now > session->start_time - kRefundCutoff) {
    return Result::Fail("已过退票截止时间（场次开始前 24 小时）");
  }
  if (Trim(reason).empty()) return Result::Fail("请填写退票原因");

  TicketType* type = core_.store.FindTicketType(ticket->ticket_type_id);
  int64_t amount = type == nullptr ? 0 : type->price_cents;
  Refund r;
  r.id = core_.store.next_refund_id++;
  r.refund_no = core_.store.NewRefundNo(now, r.id);
  r.order_no = order->order_no;
  r.ticket_no = ticket->ticket_no;
  r.amount_cents = amount;
  r.status = RefundStatus::kRefunding;
  r.created_at = now;
  r.updated_at = now;
  r.reason = reason;
  core_.store.refunds.push_back(r);
  Ticket* mutable_ticket = core_.store.FindTicket(ticket_no);
  if (mutable_ticket != nullptr) mutable_ticket->status = TicketStatus::kRefunding;
  audit::Write(core_, user_id, Role::kParticipant, "申请退票", "票",
               ticket_no, "待使用", "退款中", "成功", reason);
  core_.store.dirty = true;
  return Result::Ok("退票申请已受理，退款处理中（票已冻结，不释放库存）");
}

Result RefundService::Execute(const std::string& refund_no) {
  Refund* refund = core_.store.FindRefundByNo(refund_no);
  if (refund == nullptr) return Result::Fail("退款单不存在");
  if (refund->status == RefundStatus::kRefunded) {
    return Result::Ok("该退款已完成");
  }
  if (refund->status != RefundStatus::kRefunding &&
      refund->status != RefundStatus::kFailed) {
    return Result::Fail("当前退款状态不可执行");
  }
  if (refund->amount_cents >= kApprovalThresholdCents) {
    return Result::Fail("单笔退款超过 5000 元，需第二管理员审批后执行");
  }
  if (refund->simulated_failure) {
    return FinishRefund(refund, false, "模拟渠道失败");
  }
  return FinishRefund(refund, true, "模拟退款成功");
}

Result RefundService::FinishRefund(Refund* refund, bool success,
                                   const std::string& note) {
  int64_t now = core_.clock.Now();
  refund->updated_at = now;
  if (!success) {
    refund->status = RefundStatus::kFailed;
    ++refund->retry_count;
    notify::Send(core_, 0, "退款失败", "退款单 " + refund->refund_no +
                 " 执行失败，将自动重试；票与库存保持冻结。");
    audit::Write(core_, 0, Role::kAdmin, "退款失败", "退款", refund->refund_no,
                 "退款中", "退款失败", "失败", note);
    core_.store.dirty = true;
    return Result::Fail("退款执行失败，已记录并等待重试");
  }

  refund->status = RefundStatus::kRefunded;
  Ticket* ticket = core_.store.FindTicket(refund->ticket_no);
  if (ticket != nullptr) {
    ticket->status = TicketStatus::kRefunded;
    TicketType* type = core_.store.FindTicketType(ticket->ticket_type_id);
    if (type != nullptr && type->stock_sold > 0) --type->stock_sold;
    if (type != nullptr) waitlist_.PromoteFor(type->id);
  }
  Order* order = core_.store.FindOrderByNo(refund->order_no);
  if (order != nullptr) {
    bool all_refunded = true;
    for (const auto* t : core_.store.TicketsOfOrder(order->id)) {
      if (t->status != TicketStatus::kRefunded) all_refunded = false;
    }
    if (all_refunded) order->status = OrderStatus::kRefunded;
  }
  notify::Send(core_, 0, "退款成功",
               "退款单 " + refund->refund_no + " 已完成，票已失效并释放库存。");
  audit::Write(core_, 0, Role::kAdmin, "退款成功", "退款", refund->refund_no,
               "退款中", "已退款", "成功", note);
  core_.store.dirty = true;
  return Result::Ok("退款成功，库存已释放并触发候补递补");
}

Result RefundService::Retry(const std::string& refund_no) {
  Refund* refund = core_.store.FindRefundByNo(refund_no);
  if (refund == nullptr) return Result::Fail("退款单不存在");
  if (refund->status != RefundStatus::kFailed) {
    return Result::Fail("只有失败的退款可以重试");
  }
  if (refund->retry_count >= 3) {
    return Result::Fail("已达 3 次重试上限，请转人工处理");
  }
  refund->simulated_failure = false;  // 重试走成功通道，便于演示
  refund->status = RefundStatus::kRefunding;
  return Execute(refund_no);
}

Result RefundService::ManualComplete(const std::string& refund_no, int admin_id,
                                     const std::string& note) {
  Refund* refund = core_.store.FindRefundByNo(refund_no);
  if (refund == nullptr) return Result::Fail("退款单不存在");
  if (refund->status != RefundStatus::kFailed) {
    return Result::Fail("只有失败退款需要人工处理");
  }
  refund->simulated_failure = false;
  refund->status = RefundStatus::kRefunding;
  Result r = FinishRefund(refund, true, "人工处理：" + note);
  audit::Write(core_, admin_id, Role::kAdmin, "人工退款", "退款", refund_no,
               "退款失败", "已退款", "成功", note);
  return r;
}

Result RefundService::CancelActivity(int activity_id, int operator_id,
                                     const std::string& reason, bool force) {
  Activity* activity = core_.store.FindActivity(activity_id);
  if (activity == nullptr) return Result::Fail("活动不存在");
  if (activity->status != ActivityStatus::kPublished) {
    return Result::Fail("只有已发布的活动可以取消");
  }
  int64_t now = core_.clock.Now();
  for (auto* session : core_.store.SessionsOf(activity_id)) {
    if (!force && now > session->start_time - kRefundCutoff) {
      return Result::Fail("开场前 24 小时内组织者不能申请取消，请联系平台");
    }
  }
  activity->status = ActivityStatus::kCancelled;
  int refunded = 0;
  for (auto* session : core_.store.SessionsOf(activity_id)) {
    for (auto* ticket : core_.store.TicketsOfSession(session->id)) {
      if (ticket->status == TicketStatus::kIssued ||
          ticket->status == TicketStatus::kUsed) {
        ticket->status = TicketStatus::kRefunded;
        TicketType* type = core_.store.FindTicketType(ticket->ticket_type_id);
        if (type != nullptr && type->stock_sold > 0) --type->stock_sold;
        ++refunded;
        Order* order = core_.store.FindOrder(ticket->order_id);
        if (order != nullptr) {
          notify::Send(core_, order->user_id, "活动取消",
                       "活动《" + activity->name + "》已取消，票款将全额退还。");
        }
      }
    }
    session->status = SessionStatus::kCancelled;
  }
  for (auto& w : core_.store.waitlist) {
    if (w.session_id != 0) {
      const Session* session = core_.store.FindSession(w.session_id);
      if (session != nullptr && session->activity_id == activity_id &&
          w.status == WaitlistStatus::kWaiting) {
        w.status = WaitlistStatus::kExpired;
      }
    }
  }
  audit::Write(core_, operator_id,
               force ? Role::kAdmin : Role::kOrganizer, "取消活动", "活动",
               activity->code, "已发布", "已取消", "成功", reason);
  core_.store.dirty = true;
  return Result::Ok("活动已取消，共处理 " + IntToStr(refunded) +
                    " 张票，候补全部失效");
}

std::vector<Refund*> RefundService::Pending() {
  std::vector<Refund*> out;
  for (auto& r : core_.store.refunds) {
    if (r.status == RefundStatus::kRefunding ||
        r.status == RefundStatus::kFailed) {
      out.push_back(&r);
    }
  }
  return out;
}

}  // namespace ticket
