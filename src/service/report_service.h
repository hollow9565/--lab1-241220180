// Copyright 2026 朱旭. All rights reserved.
// 统计与导出：有效签到率口径、名单脱敏导出（REQ-028、REQ-029）。

#ifndef SRC_SERVICE_REPORT_SERVICE_H_
#define SRC_SERVICE_REPORT_SERVICE_H_

#include <cstdint>
#include <string>
#include "src/core.h"

namespace ticket {

struct ActivityStats {
  int valid_tickets = 0;   // 已出票且未退款、未取消
  int used = 0;
  int absent = 0;
  int refunded = 0;
  int waitlist_total = 0;
  int waitlist_promoted = 0;
  int64_t revenue_cents = 0;
  double checkin_rate = 0.0;
  double absent_rate = 0.0;
  double waitlist_rate = 0.0;
};

class ReportService {
 public:
  explicit ReportService(Core& core) : core_(core) {}

  ActivityStats OfActivity(int activity_id) const;
  ActivityStats OfSession(int session_id) const;
  // 导出脱敏名单（CSV），返回是否成功。
  bool ExportCsv(int activity_id, const std::string& path,
                 std::string* error) const;

 private:
  void Accumulate(int session_id, ActivityStats* stats) const;
  Core& core_;
};

}  // namespace ticket

#endif  // SRC_SERVICE_REPORT_SERVICE_H_
