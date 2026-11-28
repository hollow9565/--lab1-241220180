// Copyright 2026 朱旭. All rights reserved.

#include "src/service/trade_service.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>
#include "src/domain/text_util.h"
#include "src/service/audit_notify.h"

namespace ticket {
namespace {

const int64_t kPayWindow = 15 * 60;        // REQ-012：锁库存 15 分钟
const int64_t kBuyCutoff = 2 * 3600;       // REQ-018：开始前 2 小时停止购票
const int64_t kQrRefresh = 30;             // REQ-014：二维码 30 秒刷新
const int64_t kQrLife = 60;                // REQ-014：有效期 60 秒
const int kLimitPerSession = 4;              // REQ-011：每场每人限购 4 张

std::string EncodeAttendees(const std::vector<AttendeeInput>& people) {
  std::string out;
  for (size_t i = 0; i < people.size(); ++i) {
    if (i > 0) out += ";";
    out += Sanitize(people[i].name) + "|" + Sanitize(people[i].id_tail);
  }
  return out;
}

std::vector<AttendeeInput> DecodeAttendees(const std::string& snapshot) {
  std::vector<AttendeeInput> out;
  for (const std::string& item : Split(snapshot, ';')) {
    if (item.empty()) continue;
    std::vector<std::string> pair = Split(item, '|');
    if (pair.size() != 2) continue;
    AttendeeInput a;
    a.name = pair[0];
    a.id_tail = pair[1];
    out.push_back(a);
  }
  return out;
}

std::string NewQrToken(int ticket_id) {
  char buf[32];
  std::snprintf(buf, sizeof(buf), "QR%06d%s", ticket_id,
                LlToStr(static_cast<int64_t>(std::rand()) % 97).c_str());
  return buf;
}

}  // namespace

OrderOutcome TradeService::CreateOrder(
    int user_id, int ticket_type_id, int quantity,
    const std::vector<AttendeeInput>& attendees, const std::string& request_no) {
  OrderOutcome outcome;
  // REQ-032：同一请求号只处理一次，重复提交返回原订单。
  if (!request_no.empty()) {
    Order* existing = core_.store.FindOrderByRequest(request_no);
    if (existing != nullptr) {
      outcome.ok = true;
      outcome.order = existing;
      outcome.message = "重复请求，已返回原订单 " + existing->order_no;
      return outcome;
    }
  }

  TicketType* type = core_.store.FindTicketType(ticket_type_id);
  if (type == nullptr) {
    outcome.message = "票种不存在";
    return outcome;
  }
  Session* session = core_.store.FindSession(type->session_id);
  Activity* activity = core_.store.FindActivity(type->activity_id);
  if (session == nullptr || activity == nullptr) {
    outcome.message = "场次或活动不存在";
    return outcome;
  }
  if (activity->status != ActivityStatus::kPublished) {
    outcome.message = "活动当前不可售";
    return outcome;
  }
  if (session->status == SessionStatus::kCancelled) {
    outcome.message = "场次已取消";
    return outcome;
  }
  int64_t now = core_.clock.Now();
  if (now >= session->start_time - kBuyCutoff) {
    outcome.message = "已过购票截止时间（场次开始前 2 小时）";
    return outcome;
  }
  if (quantity <= 0) {
    outcome.message = "购票数量不合法";
    return outcome;
  }
  if (quantity > type->limit_per_user || quantity > kLimitPerSession) {
    outcome.message = "每场每人最多购买 4 张";
    return outcome;
  }
  if (static_cast<int>(attendees.size()) != quantity) {
    outcome.message = "请为每位观演人填写实名信息";
    return outcome;
  }
  if (type->Available() < quantity) {
    outcome.message = "票已售罄，可加入候补";
    outcome.waitlist_suggested = true;
    return outcome;
  }

  // REQ-011：同一证件在同一场次只能有 1 张有效票；同一订单内证件不得重复。
  for (size_t i = 0; i < attendees.size(); ++i) {
    if (attendees[i].name.empty() || attendees[i].id_tail.size() < 4) {
      outcome.message = "观演人姓名与证件后四位不能为空";
      return outcome;
    }
    for (size_t j = i + 1; j < attendees.size(); ++j) {
      if (attendees[i].id_tail == attendees[j].id_tail) {
        outcome.message = "同一订单内观演人证件不能重复";
        return outcome;
      }
    }
    for (const auto& t : core_.store.tickets) {
      if (t.session_id == type->session_id && t.id_tail == attendees[i].id_tail &&
          (t.status == TicketStatus::kIssued || t.status == TicketStatus::kUsed)) {
        outcome.message = "证件尾号 " + attendees[i].id_tail +
                          " 在本场次已有有效票（同一场次限 1 张）";
        return outcome;
      }
    }
  }
  if (ActiveTicketsOfUserInSession(user_id, type->session_id) + quantity >
      kLimitPerSession) {
    outcome.message = "超出每场限购 4 张的限制";
    return outcome;
  }

  Order order;
  order.id = core_.store.next_order_id++;
  order.order_no = core_.store.NewOrderNo(now, order.id);
  order.request_no = request_no.empty()
                         ? ("REQ-" + LlToStr(now) + "-" + IntToStr(order.id))
                         : request_no;
  order.user_id = user_id;
  order.activity_id = type->activity_id;
  order.session_id = type->session_id;
  order.ticket_type_id = type->id;
  order.quantity = quantity;
  order.amount_cents = type->price_cents * quantity;
  order.status = OrderStatus::kPendingPay;
  order.created_at = now;
  order.expire_at = now + kPayWindow;
  order.attendee_snapshot = EncodeAttendees(attendees);
  core_.store.orders.push_back(order);
  Order* created = &core_.store.orders.back();

  type->stock_locked += quantity;
  if (type->price_cents == 0) {
    // REQ-025：免费报名提交成功即报名成功，跳过支付。
    created->status = OrderStatus::kPaid;
    Result issued = IssueTickets(created, attendees);
    if (!issued.ok) {
      outcome.message = issued.message;
      return outcome;
    }
    outcome.ok = true;
    outcome.order = created;
    outcome.message = "报名成功，电子票已生成";
    return outcome;
  }

  audit::Write(core_, user_id, Role::kParticipant, "提交订单", "订单",
               created->order_no, "", "待支付", "成功",
               "购买 " + IntToStr(quantity) + " 张", created->request_no);
  core_.store.dirty = true;
  outcome.ok = true;
  outcome.order = created;
  outcome.message = "下单成功，请在 15 分钟内完成支付";
  return outcome;
}

Result TradeService::Pay(const std::string& order_no) {
  Order* order = core_.store.FindOrderByNo(order_no);
  if (order == nullptr) return Result::Fail("订单不存在");
  if (order->status == OrderStatus::kIssued) {
    return Result::Ok("订单已支付并出票");
  }
  if (order->status == OrderStatus::kCancelled) {
    return Result::Fail("订单已取消，不能支付");
  }
  if (order->status != OrderStatus::kPendingPay &&
      order->status != OrderStatus::kPaid) {
    return Result::Fail("当前订单状态不允许支付");
  }
  int64_t now = core_.clock.Now();
  if (order->status == OrderStatus::kPendingPay && now > order->expire_at) {
    CancelOrder(order_no, false);
    return Result::Fail("支付超时，订单已取消并释放库存");
  }
  order->status = OrderStatus::kPaid;
  order->paid_at = now;
  std::vector<AttendeeInput> people = DecodeAttendees(order->attendee_snapshot);
  if (static_cast<int>(people.size()) < order->quantity) {
    // 保底：观演人快照缺失时按购买人补齐。
    people.clear();
    for (int i = 0; i < order->quantity; ++i) {
      AttendeeInput a;
      a.name = "观演人" + IntToStr(i + 1);
      a.id_tail = "0000";
      people.push_back(a);
    }
  }
  Result issued = IssueTickets(order, people);
  if (!issued.ok) return issued;
  audit::Write(core_, order->user_id, Role::kParticipant, "支付成功", "订单",
               order->order_no, "待支付", "已出票", "成功", "模拟支付",
               order->request_no);
  core_.store.dirty = true;
  return Result::Ok("支付成功，已出票");
}

Result TradeService::IssueTickets(Order* order,
                                  const std::vector<AttendeeInput>& people) {
  TicketType* type = core_.store.FindTicketType(order->ticket_type_id);
  if (type == nullptr) return Result::Fail("票种不存在");
  type->stock_locked -= order->quantity;
  if (type->stock_locked < 0) type->stock_locked = 0;
  type->stock_sold += order->quantity;

  int64_t now = core_.clock.Now();
  for (int i = 0; i < order->quantity; ++i) {
    AttendeeInput person = (i < static_cast<int>(people.size()))
                               ? people[i]
                               : AttendeeInput{"观演人", "0000"};
    Ticket t;
    t.id = core_.store.next_ticket_id++;
    t.ticket_no = core_.store.NewTicketNo(now, t.id);
    t.order_id = order->id;
    t.session_id = order->session_id;
    t.ticket_type_id = order->ticket_type_id;
    t.attendee_name = person.name;
    t.id_tail = person.id_tail;
    t.qr_token = NewQrToken(t.id);
    t.qr_issued_at = now;
    t.status = TicketStatus::kIssued;
    core_.store.tickets.push_back(t);
  }
  order->status = OrderStatus::kIssued;
  if (type->Available() <= 0) type->status = TicketTypeStatus::kSoldOut;
  Session* session = core_.store.FindSession(order->session_id);
  if (session != nullptr && type->Available() <= 0) {
    bool all_empty = true;
    for (auto* t : core_.store.TicketTypesOf(session->id)) {
      if (t->Available() > 0) all_empty = false;
    }
    if (all_empty) session->status = SessionStatus::kSoldOut;
  }
  notify::Send(core_, order->user_id, "出票成功",
               "订单 " + order->order_no + " 已出票，共 " +
                   IntToStr(order->quantity) + " 张，请出示动态二维码入场。");
  core_.store.dirty = true;
  return Result::Ok("出票成功");
}

Result TradeService::CancelOrder(const std::string& order_no, bool by_user) {
  Order* order = core_.store.FindOrderByNo(order_no);
  if (order == nullptr) return Result::Fail("订单不存在");
  if (order->status != OrderStatus::kPendingPay) {
    return Result::Fail("只有待支付订单可以取消");
  }
  TicketType* type = core_.store.FindTicketType(order->ticket_type_id);
  if (type != nullptr) {
    type->stock_locked -= order->quantity;
    if (type->stock_locked < 0) type->stock_locked = 0;
  }
  order->status = OrderStatus::kCancelled;
  audit::Write(core_, order->user_id,
               by_user ? Role::kParticipant : Role::kParticipant, "取消订单",
               "订单", order->order_no, "待支付", "已取消", "成功",
               by_user ? "用户主动取消" : "超时未支付");
  core_.store.dirty = true;
  return Result::Ok("订单已取消，库存已释放");
}

std::string TradeService::RefreshQr(const std::string& ticket_no) {
  Ticket* ticket = core_.store.FindTicket(ticket_no);
  if (ticket == nullptr) return "";
  int64_t now = core_.clock.Now();
  if (now - ticket->qr_issued_at >= kQrRefresh) {
    ticket->qr_token = NewQrToken(ticket->id);
    ticket->qr_issued_at = now;
    core_.store.dirty = true;
  }
  return ticket->qr_token;
}

bool TradeService::QrValid(const Ticket& ticket) const {
  int64_t now = core_.clock.Now();
  return now - ticket.qr_issued_at <= kQrLife;
}

int TradeService::ActiveTicketsOfUserInSession(int user_id,
                                               int session_id) const {
  int count = 0;
  for (const auto& t : core_.store.tickets) {
    if (t.session_id != session_id) continue;
    if (t.status != TicketStatus::kIssued && t.status != TicketStatus::kUsed) {
      continue;
    }
    for (const auto& o : core_.store.orders) {
      if (o.id == t.order_id && o.user_id == user_id) {
        ++count;
        break;
      }
    }
  }
  // 待支付订单尚未出票，但已占用限购名额（避免重复下单绕过限购）。
  for (const auto& o : core_.store.orders) {
    if (o.user_id == user_id && o.session_id == session_id &&
        o.status == OrderStatus::kPendingPay) {
      count += o.quantity;
    }
  }
  return count;
}

std::vector<Order*> TradeService::OrdersOfUser(int user_id) {
  std::vector<Order*> out;
  for (auto& o : core_.store.orders) {
    if (o.user_id == user_id) out.push_back(&o);
  }
  std::sort(out.begin(), out.end(), [](const Order* a, const Order* b) {
    return a->created_at > b->created_at;
  });
  return out;
}

}  // namespace ticket
