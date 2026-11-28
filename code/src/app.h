// Copyright 2026 朱旭. All rights reserved.
// 应用装配：把核心数据与各业务服务组装成一个可用的对象。

#ifndef SRC_APP_H_
#define SRC_APP_H_

#include <string>
#include "src/core.h"
#include "src/service/activity_service.h"
#include "src/service/auth_service.h"
#include "src/service/checkin_service.h"
#include "src/service/inventory_service.h"
#include "src/service/refund_service.h"
#include "src/service/report_service.h"
#include "src/service/scheduler.h"
#include "src/service/trade_service.h"
#include "src/service/waitlist_service.h"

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

#endif  // SRC_APP_H_
