#include "ps5vm/cpu/interpreter.h"
#include "ps5vm/utils/binary.h"
#include <algorithm>

namespace ps5vm {

Trap Interpreter::step(CpuState& s) {
  if (!code) return {TrapKind::Fault, "no code"};
  if (s.pc >= code->size()) return {TrapKind::Fault, "pc out of range"};
  uint8_t op = (*code)[static_cast<size_t>(s.pc++)];
  det->tick(50);
  switch (op) {
    case 0x00:
      return {};
    case 0x01: {
      if (s.pc + 1 + 8 > code->size()) return {TrapKind::Fault, "movi truncated"};
      uint8_t reg = (*code)[static_cast<size_t>(s.pc++)];
      uint64_t imm = read_u64(*code, static_cast<size_t>(s.pc));
      s.pc += 8;
      if (reg >= s.r.size()) return {TrapKind::Fault, "bad reg"};
      s.r[reg] = imm;
      return {};
    }
    case 0x02: {
      if (s.pc + 2 > code->size()) return {TrapKind::Fault, "add truncated"};
      uint8_t dst = (*code)[static_cast<size_t>(s.pc++)];
      uint8_t src = (*code)[static_cast<size_t>(s.pc++)];
      if (dst >= s.r.size() || src >= s.r.size()) return {TrapKind::Fault, "bad reg"};
      s.r[dst] = s.r[dst] + s.r[src];
      return {};
    }
    case 0x03: {
      if (s.pc + 2 > code->size()) return {TrapKind::Fault, "load truncated"};
      uint8_t dst = (*code)[static_cast<size_t>(s.pc++)];
      uint8_t areg = (*code)[static_cast<size_t>(s.pc++)];
      if (dst >= s.r.size() || areg >= s.r.size()) return {TrapKind::Fault, "bad reg"};
      uint64_t addr = s.r[areg];
      const uint8_t* p = as->translate(addr, 8, static_cast<uint8_t>(Perm::R));
      if (!p) return {TrapKind::Fault, "mem read fault"};
      s.r[dst] = read_u64_le(p);
      return {};
    }
    case 0x04: {
      if (s.pc + 2 > code->size()) return {TrapKind::Fault, "store truncated"};
      uint8_t src = (*code)[static_cast<size_t>(s.pc++)];
      uint8_t areg = (*code)[static_cast<size_t>(s.pc++)];
      if (src >= s.r.size() || areg >= s.r.size()) return {TrapKind::Fault, "bad reg"};
      uint64_t addr = s.r[areg];
      uint8_t* p = as->translate(addr, 8, static_cast<uint8_t>(Perm::W));
      if (!p) return {TrapKind::Fault, "mem write fault"};
      std::vector<uint8_t> tmp;
      tmp.reserve(8);
      write_u64(tmp, s.r[src]);
      std::copy(tmp.begin(), tmp.end(), p);
      return {};
    }
    case 0x05: {
      if (s.pc + 4 > code->size()) return {TrapKind::Fault, "syscall truncated"};
      uint32_t id = read_u32(*code, static_cast<size_t>(s.pc));
      s.pc += 4;
      return {TrapKind::Syscall, {}, id};
    }
    case 0x06: {
      if (s.pc + 4 > code->size()) return {TrapKind::Fault, "jmp truncated"};
      int32_t rel = static_cast<int32_t>(read_u32(*code, static_cast<size_t>(s.pc)));
      s.pc += 4;
      int64_t npc = static_cast<int64_t>(s.pc) + static_cast<int64_t>(rel);
      if (npc < 0) return {TrapKind::Fault, "jmp underflow"};
      s.pc = static_cast<uint64_t>(npc);
      return {};
    }
    case 0x07: {
      if (s.pc + 1 + 4 > code->size()) return {TrapKind::Fault, "jz truncated"};
      uint8_t reg = (*code)[static_cast<size_t>(s.pc++)];
      int32_t rel = static_cast<int32_t>(read_u32(*code, static_cast<size_t>(s.pc)));
      s.pc += 4;
      if (reg >= s.r.size()) return {TrapKind::Fault, "bad reg"};
      if (s.r[reg] == 0) {
        int64_t npc = static_cast<int64_t>(s.pc) + static_cast<int64_t>(rel);
        if (npc < 0) return {TrapKind::Fault, "jz underflow"};
        s.pc = static_cast<uint64_t>(npc);
      }
      return {};
    }
    case 0x08: {
      if (s.pc + 2 > code->size()) return {TrapKind::Fault, "mov truncated"};
      uint8_t dst = (*code)[static_cast<size_t>(s.pc++)];
      uint8_t src = (*code)[static_cast<size_t>(s.pc++)];
      if (dst >= s.r.size() || src >= s.r.size()) return {TrapKind::Fault, "bad reg"};
      s.r[dst] = s.r[src];
      return {};
    }
    case 0x09: {
      if (s.pc + 2 > code->size()) return {TrapKind::Fault, "sub truncated"};
      uint8_t dst = (*code)[static_cast<size_t>(s.pc++)];
      uint8_t src = (*code)[static_cast<size_t>(s.pc++)];
      if (dst >= s.r.size() || src >= s.r.size()) return {TrapKind::Fault, "bad reg"};
      s.r[dst] = s.r[dst] - s.r[src];
      return {};
    }
    case 0x0A: {
      if (s.pc + 2 > code->size()) return {TrapKind::Fault, "xor truncated"};
      uint8_t dst = (*code)[static_cast<size_t>(s.pc++)];
      uint8_t src = (*code)[static_cast<size_t>(s.pc++)];
      if (dst >= s.r.size() || src >= s.r.size()) return {TrapKind::Fault, "bad reg"};
      s.r[dst] = s.r[dst] ^ s.r[src];
      return {};
    }
    case 0x10: {
      if (s.pc + 2 > code->size()) return {TrapKind::Fault, "load8 truncated"};
      uint8_t dst = (*code)[static_cast<size_t>(s.pc++)];
      uint8_t areg = (*code)[static_cast<size_t>(s.pc++)];
      if (dst >= s.r.size() || areg >= s.r.size()) return {TrapKind::Fault, "bad reg"};
      uint64_t addr = s.r[areg];
      const uint8_t* p = as->translate(addr, 1, static_cast<uint8_t>(Perm::R));
      if (!p) return {TrapKind::Fault, "mem read fault"};
      s.r[dst] = *p;
      return {};
    }
    case 0x11: {
      if (s.pc + 2 > code->size()) return {TrapKind::Fault, "store8 truncated"};
      uint8_t src = (*code)[static_cast<size_t>(s.pc++)];
      uint8_t areg = (*code)[static_cast<size_t>(s.pc++)];
      if (src >= s.r.size() || areg >= s.r.size()) return {TrapKind::Fault, "bad reg"};
      uint64_t addr = s.r[areg];
      uint8_t* p = as->translate(addr, 1, static_cast<uint8_t>(Perm::W));
      if (!p) return {TrapKind::Fault, "mem write fault"};
      *p = static_cast<uint8_t>(s.r[src] & 0xFF);
      return {};
    }
    case 0xFF:
      s.halted = true;
      return {TrapKind::Halt, "halt"};
    default:
      return {TrapKind::Fault, "unknown opcode"};
  }
}

} // namespace ps5vm
