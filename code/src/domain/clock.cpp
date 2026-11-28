// Copyright 2026 朱旭. All rights reserved.

#include "src/domain/clock.h"

#include <cstdint>
#include <ctime>

namespace ticket {

Clock::Clock() : base_(static_cast<int64_t>(std::time(nullptr))) {}

int64_t Clock::Now() const {
  return static_cast<int64_t>(std::time(nullptr)) + offset_;
}

void Clock::Advance(int64_t seconds) {
  if (seconds > 0) offset_ += seconds;
}

void Clock::Rewind(int64_t seconds) {
  if (seconds > 0 && offset_ >= seconds) offset_ -= seconds;
}

void Clock::Reset() { offset_ = 0; }

void Clock::SetNow(int64_t epoch) {
  offset_ = epoch - static_cast<int64_t>(std::time(nullptr));
}

}  // namespace ticket
