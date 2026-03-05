#pragma once

#include "ps5vm/utils/log.h"
#include <string>

namespace ps5vm {

struct RunOptions {
  std::string vfs_root;
  LogLevel log_level = LogLevel::LogInfo;
  bool deterministic = true;
  uint64_t seed = 1;
};

struct RunResult {
  int exit_code = 0;
  std::string error;
};

} // namespace ps5vm
