#pragma once

#include <array>
#include <cstdint>
#include <string>

namespace ps5vm {

struct CpuState {
  std::array<uint64_t, 8> r{};
  uint64_t pc = 0;
  bool halted = false;
};

enum class TrapKind { None, Fault, Syscall, Halt };

struct Trap {
  TrapKind kind = TrapKind::None;
  std::string msg;
  uint32_t syscall_id = 0;
};

} // namespace ps5vm
