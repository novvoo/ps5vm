#pragma once

#include "ps5vm/vm/run_options.h"
#include <string_view>

namespace ps5vm {

RunResult run_file(std::string_view path, const RunOptions& opt);

} // namespace ps5vm
