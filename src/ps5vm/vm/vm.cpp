#include "ps5vm/vm/vm.h"
#include <algorithm>

namespace ps5vm {

Vm::Vm(const RunOptions& o)
    : log{.level = o.log_level}, opt(o), vfs(o.vfs_root), det(o.seed) {
  k.log = log;
  k.as = &as;
  k.vfs = &vfs;
  k.det = &det;
  cpu.log = &log;
  cpu.as = &as;
  cpu.det = &det;
}

bool Vm::load(const FormatA& a, std::string& err) {
  constexpr uint64_t code_base = 0x00100000;
  constexpr uint64_t data_base = 0x00200000;
  constexpr uint64_t stack_base = 0x00300000;
  constexpr uint64_t stack_size = 0x00020000;
  constexpr uint64_t heap_base = 0x00400000;
  constexpr uint64_t heap_size = 0x00400000;

  if (a.code.empty()) {
    err = "empty code";
    return false;
  }

  uint64_t code_map = align_up(std::max<uint64_t>(a.code.size(), 1), 0x1000);
  uint64_t data_map = align_up(std::max<uint64_t>(a.data.size(), 1), 0x1000);

  if (!as.map(code_base, code_map,
              static_cast<uint8_t>(Perm::R) | static_cast<uint8_t>(Perm::W) | static_cast<uint8_t>(Perm::X))) {
    err = "failed to map code";
    return false;
  }
  if (!as.map(data_base, data_map, static_cast<uint8_t>(Perm::R) | static_cast<uint8_t>(Perm::W))) {
    err = "failed to map data";
    return false;
  }
  if (!as.map(stack_base, stack_size, static_cast<uint8_t>(Perm::R) | static_cast<uint8_t>(Perm::W))) {
    err = "failed to map stack";
    return false;
  }
  if (!as.map(heap_base, heap_size, static_cast<uint8_t>(Perm::R) | static_cast<uint8_t>(Perm::W))) {
    err = "failed to map heap";
    return false;
  }

  {
    uint8_t* p = as.translate(code_base, a.code.size(), static_cast<uint8_t>(Perm::W));
    if (!p) {
      err = "code map not writable during load";
      return false;
    }
    std::copy(a.code.begin(), a.code.end(), p);
    as.protect(code_base, align_up(a.code.size(), 0x1000), static_cast<uint8_t>(Perm::R) | static_cast<uint8_t>(Perm::X));
  }
  {
    uint8_t* p = as.translate(data_base, a.data.size(), static_cast<uint8_t>(Perm::W));
    if (!p) {
      err = "data map not writable during load";
      return false;
    }
    std::copy(a.data.begin(), a.data.end(), p);
  }

  code_ptr = &a.code;
  if (a.entry_pc >= a.code.size()) {
    err = "entry out of range";
    return false;
  }
  s.pc = a.entry_pc;
  s.r[7] = stack_base + stack_size;
  cpu.code = code_ptr;
  k.heap_base = heap_base;
  k.heap_end = heap_base + heap_size;
  k.heap_brk = heap_base;
  return true;
}

RunResult Vm::run() {
  RunResult rr;
  int exit_code = 0;
  std::string err;
  uint64_t steps = 0;
  while (!s.halted) {
    if (++steps > 50'000'000) {
      rr.error = "instruction limit reached";
      rr.exit_code = 1;
      return rr;
    }
    Trap t = cpu.step(s);
    if (t.kind == TrapKind::None) continue;
    if (t.kind == TrapKind::Halt) break;
    if (t.kind == TrapKind::Fault) {
      rr.error = t.msg;
      rr.exit_code = 1;
      return rr;
    }
    if (t.kind == TrapKind::Syscall) {
      bool cont = k.handle_syscall(s, t.syscall_id, exit_code, err);
      if (!cont) {
        if (!err.empty()) {
          rr.error = err;
          rr.exit_code = 1;
          return rr;
        }
        rr.exit_code = exit_code;
        return rr;
      }
    }
  }
  rr.exit_code = exit_code;
  return rr;
}

} // namespace ps5vm
