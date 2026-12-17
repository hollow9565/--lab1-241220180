// Copyright 2026 朱旭. All rights reserved.

#include "src/core.h"

#include <windows.h>
#include <string>
#include "src/domain/text_util.h"

namespace ticket {

Core::Core() = default;

bool Core::Initialize(const std::string& dir) {
  data_dir = dir;
  CreateDirectoryW(ToWide(dir).c_str(), nullptr);
  store.data_dir = dir;
  store.Load(dir);
  if (store.users.empty()) {
    store.Seed(clock.Now());
    store.Save();
  }
  return true;
}

}  // namespace ticket
