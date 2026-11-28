// Copyright 2026 朱旭. All rights reserved.
// 应用装配：把核心数据与各业务服务组装成一个可用的对象。

#ifndef TICKET_APP_H_
#define TICKET_APP_H_

#include <string>
#include "core.h"
#include "service/activity_service.h"
#include "service/auth_service.h"
#include "service/checkin_service.h"
#include "service/inventory_service.h"
#include "service/refund_service.h"
#include "service/report_service.h"
#include "service/scheduler.h"
#include "service/trade_service.h"
#include "service/waitlist_service.h"

namespace ticket {

class App {
 public:
  explicit App(const std::string& data_dir);
  bool Init();

  Core core;
  AuthService auth;
  ActivityService activity;
  InventoryService inventory;
  TradeService trade;
  WaitlistService waitlist;
  CheckinService checkin;
  RefundService refund;
  ReportService report;
  Scheduler scheduler;

  User* current_user = nullptr;

 private:
  std::string data_dir_;
};

}  // namespace ticket

#endif  // TICKET_APP_H_
