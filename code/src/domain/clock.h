#include <cstdint>
// Copyright 2026 朱旭. All rights reserved.
// 模拟时钟：支持推进时间以演示超时取消、候补递补、缺席标记等定时规则。

#ifndef SRC_DOMAIN_CLOCK_H_
#define SRC_DOMAIN_CLOCK_H_

namespace ticket {

class Clock {
 public:
  Clock();
  // 当前时间（epoch 秒），等于真实时间加上人为推进的偏移。
  int64_t Now() const;
  void Advance(int64_t seconds);
  void Rewind(int64_t seconds);
  void Reset();
  int64_t offset_seconds() const { return offset_; }
  void SetNow(int64_t epoch);  // 测试用：直接把当前时间指向某刻度

 private:
  int64_t offset_ = 0;
  int64_t base_ = 0;
};

}  // namespace ticket

#endif  // SRC_DOMAIN_CLOCK_H_
