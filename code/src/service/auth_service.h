// Copyright 2026 朱旭. All rights reserved.
// 认证与授权：登录、角色切换、越权判定（REQ-002、REQ-003、REQ-004）。

#ifndef SRC_SERVICE_AUTH_SERVICE_H_
#define SRC_SERVICE_AUTH_SERVICE_H_

#include <string>
#include "src/core.h"
#include "src/service/result.h"

namespace ticket {

class AuthService {
 public:
  explicit AuthService(Core& core) : core_(core) {}

  User* Login(const std::string& phone, const std::string& password);
  Result SwitchRole(User* user, Role role);
  static bool HasRole(const User& user, Role role);
  // 权限表：角色是否允许执行某个动作。
  static bool Allows(Role role, const std::string& action);

 private:
  Core& core_;
};

}  // namespace ticket

#endif  // SRC_SERVICE_AUTH_SERVICE_H_
