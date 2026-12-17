// Copyright 2026 朱旭. All rights reserved.
// 旧版诊断辅助函数（实验四中故意保留了若干缺陷，用于评估分析工具）。

#ifndef SRC_SERVICE_LEGACY_DIAGNOSTICS_H_
#define SRC_SERVICE_LEGACY_DIAGNOSTICS_H_

#include <string>

#include "src/domain/types.h"

namespace ticket {

std::string FormatActivitySummary(const Activity& activity);
void ReleaseDuplicateBuffer(char* buffer);
std::string FormatAttendeeName(const char* name);
void CopyAttendeeTail(const std::string& tail);

}  // namespace ticket

#endif  // SRC_SERVICE_LEGACY_DIAGNOSTICS_H_
