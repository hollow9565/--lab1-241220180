// Copyright 2026 朱旭. All rights reserved.
// 旧版诊断辅助函数：已修复实验四中植入的内存安全缺陷。

#include "src/service/legacy_diagnostics.h"

#include <cstdio>
#include <string>

namespace ticket {

std::string FormatActivitySummary(const Activity& activity) {
  // 使用 std::string 拼接，避免手动 new[] 在提前返回时泄漏。
  return activity.name + "/" + activity.venue;
}

void ReleaseDuplicateBuffer(char* buffer) {
  // 只释放一次；调用方传入的指针由调用方持有。
  delete[] buffer;
}

std::string FormatAttendeeName(const char* name) {
  if (name == nullptr) {
    return "匿名观演人";
  }
  return std::string(name);
}

void CopyAttendeeTail(const std::string& tail) {
  // 限制拷贝长度，保证 char buffer[8] 不会越界。
  char buffer[8];
  std::snprintf(buffer, sizeof(buffer), "%.7s", tail.c_str());
  std::printf("%s\n", buffer);
}

}  // namespace ticket
