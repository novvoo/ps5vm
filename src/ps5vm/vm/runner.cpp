#include "ps5vm/vm/runner.h"
#include "ps5vm/vm/vm.h"
#include "ps5vm/utils/file.h"

namespace ps5vm {

RunResult run_file(std::string_view path, const RunOptions& opt) {
  RunResult rr;
  Logger log;
  log.level = opt.log_level;

  std::string err;
  auto bytes = read_all_bytes(path, err);
  if (!bytes) {
    rr.error = err;
    rr.exit_code = 1;
    return rr;
  }
  auto fmt = parse_format_a(*bytes, err);
  if (!fmt) {
    rr.error = err;
    rr.exit_code = 1;
    return rr;
  }

  Vm vm(opt);
  if (!vm.load(*fmt, err)) {
    rr.error = err;
    rr.exit_code = 1;
    return rr;
  }
  rr = vm.run();
  if (!rr.error.empty()) log.logf(LogLevel::LogError, "vm", rr.error);
  return rr;
}

} // namespace ps5vm
