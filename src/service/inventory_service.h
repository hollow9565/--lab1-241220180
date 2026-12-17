// Copyright 2026 朱旭. All rights reserved.
// 库存与容量控制：锁定、释放、售出、退款回补（REQ-010、REQ-033）。

#ifndef SRC_SERVICE_INVENTORY_SERVICE_H_
#define SRC_SERVICE_INVENTORY_SERVICE_H_

#include <cstdint>
#include "src/core.h"
#include "src/service/result.h"

namespace ticket {

class InventoryService {
 public:
  explicit InventoryService(Core& core) : core_(core) {}

  // 下单锁库存；库存不足返回失败（REQ-033：不超卖）。
  Result Lock(TicketType* type, int qty);
  // 取消订单/超时取消时释放锁定。
  void ReleaseLock(TicketType* type, int qty);
  // 支付成功：锁定转已售。
  void ConfirmSale(TicketType* type, int qty);
  // 退款成功：已售减一并回到可售。
  void ReturnOne(TicketType* type);
  // 根据时间与库存刷新票种与场次状态。
  void RefreshStatus(TicketType* type, int64_t now);
  int SoldOfSession(int session_id) const;

 private:
  Core& core_;
};

}  // namespace ticket

#endif  // SRC_SERVICE_INVENTORY_SERVICE_H_
