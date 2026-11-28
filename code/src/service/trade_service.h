// Copyright 2026 朱旭. All rights reserved.
// 交易与出票：下单锁库存、支付、出票、取消、动态二维码（REQ-012～REQ-015）。

#ifndef TICKET_SERVICE_TRADE_SERVICE_H_
#define TICKET_SERVICE_TRADE_SERVICE_H_

#include <string>
#include <vector>
#include "core.h"
#include "service/result.h"

namespace ticket {

struct AttendeeInput {
  std::string name;
  std::string id_tail;
};

struct OrderOutcome {
  bool ok = false;
  std::string message;
  Order* order = nullptr;
  bool waitlist_suggested = false;
};

class TradeService {
 public:
  explicit TradeService(Core& core) : core_(core) {}

  OrderOutcome CreateOrder(int user_id, int ticket_type_id, int quantity,
                           const std::vector<AttendeeInput>& attendees,
                           const std::string& request_no);
  Result Pay(const std::string& order_no);
  Result CancelOrder(const std::string& order_no, bool by_user);
  // 刷新动态二维码，返回新令牌（30 秒刷新一次，REQ-014）。
  std::string RefreshQr(const std::string& ticket_no);
  bool QrValid(const Ticket& ticket) const;
  int ActiveTicketsOfUserInSession(int user_id, int session_id) const;
  std::vector<Order*> OrdersOfUser(int user_id);

 private:
  Result IssueTickets(Order* order, const std::vector<AttendeeInput>& people);
  Core& core_;
};

}  // namespace ticket

#endif  // TICKET_SERVICE_TRADE_SERVICE_H_
