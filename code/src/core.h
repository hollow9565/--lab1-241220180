// Copyright 2026 朱旭. All rights reserved.
// 应用核心：聚合数据仓库与时钟，供各业务服务使用。

#ifndef SRC_CORE_H_
#define SRC_CORE_H_

#include <string>
#include "src/data/store.h"
#include "src/domain/clock.h"

namespace ticket {

class Core {
 public:
  Core();
  // 载入数据；若目录为空则写入演示数据。
  bool Initialize(const std::string& data_dir);
  bool Persist() { return store.Save(); }

  Store store;
  Clock clock;
  std::string data_dir;
};

}  // namespace ticket

#endif  // SRC_CORE_H_
