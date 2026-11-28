// Copyright 2026 朱旭. All rights reserved.
// 定时任务：超时取消、候补递补、缺席标记、场次与活动结束（REQ-008、REQ-013、REQ-024）。

#ifndef TICKET_SERVICE_SCHEDULER_H_
#define TICKET_SERVICE_SCHEDULER_H_

#include "core.h"
#include "service/activity_service.h"
#include "service/checkin_service.h"
#include "service/inventory_service.h"
#include "service/refund_service.h"
#include "service/trade_service.h"
#include "service/waitlist_service.h"

namespace ticket {

class Scheduler {
 public:
  Scheduler(Core& core, TradeService& trade, WaitlistService& waitlist,
            CheckinService& checkin, ActivityService& activity)
      : core_(core),
        trade_(trade),
        waitlist_(waitlist),
        checkin_(checkin),
        activity_(activity),
        inventory_(core) {}

  // 执行一轮定时检查，返回本次处理的事件数。
  int Tick();

 private:
  int CancelExpiredOrders();
  int EndFinishedActivities();
  Core& core_;
  TradeService& trade_;
  WaitlistService& waitlist_;
  CheckinService& checkin_;
  ActivityService& activity_;
  InventoryService inventory_;
};

}  // namespace ticket

#endif  // TICKET_SERVICE_SCHEDULER_H_
