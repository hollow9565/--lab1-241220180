// Copyright 2026 朱旭. All rights reserved.

#include "src/service/audit_notify.h"

#include <cstdio>
#include <string>

namespace ticket {
namespace audit {

void Write(Core& core, int operator_id, Role role, const std::string& action,
           const std::string& object_type, const std::string& object_id,
           const std::string& before, const std::string& after,
           const std::string& result, const std::string& reason,
           const std::string& request_no) {
  AuditLog log;
  log.id = core.store.next_audit_id++;
  log.time = core.clock.Now();
  log.operator_id = operator_id;
  log.role = role;
  log.action = action;
  log.object_type = object_type;
  log.object_id = object_id;
  log.before_value = before;
  log.after_value = after;
  log.result = result;
  log.reason = reason;
  log.ip = "127.0.0.1";
  log.request_no = request_no;
  char trace[32];
  std::snprintf(trace, sizeof(trace), "TR-%06d", log.id);
  log.trace_id = trace;
  core.store.audit_logs.push_back(log);
  core.store.dirty = true;
}

}  // namespace audit

namespace notify {

void Send(Core& core, int user_id, const std::string& kind,
          const std::string& content) {
  Notification a;
  a.id = core.store.next_notification_id++;
  a.user_id = user_id;
  a.kind = kind;
  a.channel = "站内信";
  a.content = content;
  a.created_at = core.clock.Now();
  core.store.notifications.push_back(a);

  Notification b = a;
  b.id = core.store.next_notification_id++;
  b.channel = "模拟短信";
  core.store.notifications.push_back(b);
  core.store.dirty = true;
}

}  // namespace notify
}  // namespace ticket
