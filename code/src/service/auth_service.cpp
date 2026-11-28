// Copyright 2026 朱旭. All rights reserved.

#include "src/service/auth_service.h"

#include <algorithm>
#include <string>

namespace ticket {

User* AuthService::Login(const std::string& phone, const std::string& password) {
  User* user = core_.store.FindUserByPhone(phone);
  if (user == nullptr || !user->enabled) return nullptr;
  if (user->password != password) return nullptr;
  return user;
}

Result AuthService::SwitchRole(User* user, Role role) {
  if (user == nullptr) return Result::Fail("用户不存在");
  if (!HasRole(*user, role)) return Result::Fail("无权限：该账号未授予此角色");
  user->current_role = role;
  return Result::Ok(std::string("已切换为") + ToChinese(role));
}

bool AuthService::HasRole(const User& user, Role role) {
  return std::find(user.roles.begin(), user.roles.end(), role) !=
         user.roles.end();
}

bool AuthService::Allows(Role role, const std::string& action) {
  if (role == Role::kAdmin) {
    // 管理员不能直接修改组织者活动内容，只能下架或要求整改（REQ-002）。
    return action != "edit_activity_content";
  }
  if (role == Role::kOrganizer) {
    return action == "manage_activity" || action == "submit_audit" ||
           action == "publish" || action == "view_own_stats" ||
           action == "export_list" || action == "apply_cancel" ||
           action == "buy_ticket";
  }
  if (role == Role::kChecker) {
    return action == "checkin_scan" || action == "manual_review";
  }
  return action == "view_activity" || action == "buy_ticket" ||
         action == "join_waitlist" || action == "view_own_order" ||
         action == "refund_own";
}

}  // namespace ticket
