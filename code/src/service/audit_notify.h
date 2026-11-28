// Copyright 2026 朱旭. All rights reserved.
// 审计日志与通知：对应 REQ-039（14 字段、只追加）与 REQ-026（站内信+短信）。

#ifndef TICKET_SERVICE_AUDIT_NOTIFY_H_
#define TICKET_SERVICE_AUDIT_NOTIFY_H_

#include <string>
#include "core.h"

namespace ticket {
namespace audit {

// 写入一条审计日志，日志 ID 与时间由系统填充。
void Write(Core& core, int operator_id, Role role, const std::string& action,
           const std::string& object_type, const std::string& object_id,
           const std::string& before, const std::string& after,
           const std::string& result, const std::string& reason,
           const std::string& request_no = "");

}  // namespace audit

namespace notify {

// 同时写入一条站内信与一条模拟短信（REQ-026）。
void Send(Core& core, int user_id, const std::string& kind,
          const std::string& content);

}  // namespace notify
}  // namespace ticket

#endif  // TICKET_SERVICE_AUDIT_NOTIFY_H_
