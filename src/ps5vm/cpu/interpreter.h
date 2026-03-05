#pragma once

#include "ps5vm/cpu/cpu_state.h"
#include "ps5vm/mem/address_space.h"
#include "ps5vm/pal/determinism.h"
#include "ps5vm/utils/log.h"
#include <vector>

namespace ps5vm {

struct Interpreter {
  const Logger* log = nullptr;
  const std::vector<uint8_t>* code = nullptr;
  AddressSpace* as = nullptr;
  Determinism* det = nullptr;

  Trap step(CpuState& s);
};

} // namespace ps5vm
