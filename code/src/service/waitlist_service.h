// Copyright 2026 朱旭. All rights reserved.
// 候补与递补：FIFO 排队、30 分钟支付截止、开始前 2 小时停止（REQ-016、REQ-017）。

#ifndef SRC_SERVICE_WAITLIST_SERVICE_H_
#define SRC_SERVICE_WAITLIST_SERVICE_H_

#include <vector>
#include "src/core.h"
#include "src/service/result.h"
#include "src/service/trade_service.h"

namespace ticket {

class WaitlistService {
 public:
  WaitlistService(Core& core, TradeService& trade)
      : core_(core), trade_(trade) {}

  Result Join(int user_id, int ticket_type_id);
  Result Cancel(int waitlist_id, int user_id);
  // 释放库存后按 FIFO 递补，返回成功递补数量。
  int PromoteFor(int ticket_type_id);
  // 处理超过 30 分钟未支付的递补记录。
  int ExpireOverdue();
  std::vector<WaitlistEntry*> OfUser(int user_id);
  bool HasActive(int user_id, int ticket_type_id) const;
  int QueuePosition(int waitlist_id) const;
  int ActiveCount(int user_id) const;

 private:
  Core& core_;
  TradeService& trade_;
};

}  // namespace ticket

#endif  // SRC_SERVICE_WAITLIST_SERVICE_H_
