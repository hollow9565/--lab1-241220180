// Copyright 2026 朱旭. All rights reserved.

#include "src/app.h"

#include <string>

namespace ticket {

App::App(const std::string& data_dir)
    : auth(core),
      activity(core),
      inventory(core),
      trade(core),
      waitlist(core, trade),
      checkin(core),
      refund(core, waitlist),
      report(core),
      scheduler(core, trade, waitlist, checkin, activity),
      data_dir_(data_dir) {}  // NOLINT(whitespace/indent_namespace)

bool App::Init() { return core.Initialize(data_dir_); }

}  // namespace ticket
