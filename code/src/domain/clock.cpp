// Copyright 2026 朱旭. All rights reserved.

#include "domain/clock.h"

#include <ctime>

namespace ticket {

Clock::Clock() : base_(static_cast<long long>(std::time(nullptr))) {}

long long Clock::Now() const {
  return static_cast<long long>(std::time(nullptr)) + offset_;
}

void Clock::Advance(long long seconds) {
  if (seconds > 0) offset_ += seconds;
}

void Clock::Rewind(long long seconds) {
  if (seconds > 0 && offset_ >= seconds) offset_ -= seconds;
}

void Clock::Reset() { offset_ = 0; }

void Clock::SetNow(long long epoch) {
  offset_ = epoch - static_cast<long long>(std::time(nullptr));
}

}  // namespace ticket
