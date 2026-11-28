// Copyright 2026 朱旭. All rights reserved.
// 业务操作返回值：统一携带成功标志与面向用户的提示文案。

#ifndef SRC_SERVICE_RESULT_H_
#define SRC_SERVICE_RESULT_H_

#include <string>

namespace ticket {

struct Result {
  bool ok = false;
  std::string message;

  static Result Ok(const std::string& text = "") {
    Result r;
    r.ok = true;
    r.message = text;
    return r;
  }
  static Result Fail(const std::string& text) {
    Result r;
    r.ok = false;
    r.message = text;
    return r;
  }
};

}  // namespace ticket

#endif  // SRC_SERVICE_RESULT_H_
