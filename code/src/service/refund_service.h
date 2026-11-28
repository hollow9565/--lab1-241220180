// Copyright 2026 朱旭. All rights reserved.
// 退款与取消：按票退款、失败重试、活动取消全额退（REQ-019、REQ-020、REQ-044）。

#ifndef SRC_SERVICE_REFUND_SERVICE_H_
#define SRC_SERVICE_REFUND_SERVICE_H_

#include <string>
#include <vector>
#include "src/core.h"
#include "src/service/result.h"
#include "src/service/waitlist_service.h"

namespace ticket {

class RefundService {
 public:
  RefundService(Core& core, WaitlistService& waitlist)
      : core_(core), waitlist_(waitlist) {}

  Result Request(const std::string& ticket_no, int user_id,
                 const std::string& reason);
  Result Execute(const std::string& refund_no);
  Result Retry(const std::string& refund_no);
  Result ManualComplete(const std::string& refund_no, int admin_id,
                        const std::string& note);
  Result CancelActivity(int activity_id, int operator_id,
                        const std::string& reason, bool force);
  std::vector<Refund*> Pending();
  static const int kApprovalThresholdCents = 500000;  // 5000 元

 private:
  Result FinishRefund(Refund* refund, bool success,
                      const std::string& note);
  Core& core_;
  WaitlistService& waitlist_;
};

}  // namespace ticket

#endif  // SRC_SERVICE_REFUND_SERVICE_H_
