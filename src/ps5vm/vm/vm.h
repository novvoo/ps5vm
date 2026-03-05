#pragma once

#include "ps5vm/cpu/interpreter.h"
#include "ps5vm/kernel/kernel.h"
#include "ps5vm/loader/format_a.h"
#include "ps5vm/mem/address_space.h"
#include "ps5vm/pal/determinism.h"
#include "ps5vm/pal/vfs.h"
#include "ps5vm/utils/log.h"
#include "ps5vm/vm/run_options.h"
#include <string>

namespace ps5vm {

struct Vm {
  Logger log;
  RunOptions opt;
  Vfs vfs;
  AddressSpace as;
  Determinism det;
  Kernel k;
  Interpreter cpu;
  CpuState s;
  const std::vector<uint8_t>* code_ptr = nullptr;

  explicit Vm(const RunOptions& o);

  bool load(const FormatA& a, std::string& err);
  RunResult run();
};

} // namespace ps5vm
