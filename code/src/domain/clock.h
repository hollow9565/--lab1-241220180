// Copyright 2026 朱旭. All rights reserved.
// 模拟时钟：支持推进时间以演示超时取消、候补递补、缺席标记等定时规则。

#ifndef TICKET_DOMAIN_CLOCK_H_
#define TICKET_DOMAIN_CLOCK_H_

namespace ticket {

class Clock {
 public:
  Clock();
  // 当前时间（epoch 秒），等于真实时间加上人为推进的偏移。
  long long Now() const;
  void Advance(long long seconds);
  void Rewind(long long seconds);
  void Reset();
  long long offset_seconds() const { return offset_; }
  void SetNow(long long epoch);  // 测试用：直接把当前时间指向某刻度

 private:
  long long offset_ = 0;
  long long base_ = 0;
};

}  // namespace ticket

#endif  // TICKET_DOMAIN_CLOCK_H_
