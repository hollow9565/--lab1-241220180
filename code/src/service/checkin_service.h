// Copyright 2026 朱旭. All rights reserved.
// 现场签到：动态码核验、证件后四位、重复签到、人工复核与缺席标记。

#ifndef TICKET_SERVICE_CHECKIN_SERVICE_H_
#define TICKET_SERVICE_CHECKIN_SERVICE_H_

#include <string>
#include "core.h"
#include "service/result.h"

namespace ticket {

struct CheckinOutcome {
  bool ok = false;
  bool need_review = false;
  std::string message;
  Ticket* ticket = nullptr;
};

class CheckinService {
 public:
  explicit CheckinService(Core& core) : core_(core) {}

  // 扫码核验：ticket_no_or_qr 可以是票号，也可以是当前动态二维码令牌。
  CheckinOutcome Verify(const std::string& ticket_no_or_qr,
                        const std::string& id_tail, int operator_id,
                        Role role);
  Result ManualReview(const std::string& ticket_no, const std::string& reason,
                      int operator_id, Role role);
  Result Undo(const std::string& ticket_no, const std::string& reason,
              int operator_id);
  int MarkAbsent();
  int CheckedInCount(int session_id) const;
  bool InCheckinWindow(const Session& session) const;

 private:
  Core& core_;
};

}  // namespace ticket

#endif  // TICKET_SERVICE_CHECKIN_SERVICE_H_
