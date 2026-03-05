#pragma once

#include "ps5vm/cpu/cpu_state.h"
#include "ps5vm/mem/address_space.h"
#include "ps5vm/pal/determinism.h"
#include "ps5vm/pal/vfs.h"
#include "ps5vm/utils/log.h"
#include <fstream>
#include <optional>
#include <vector>

namespace ps5vm {

struct Kernel {
  Logger log;
  AddressSpace* as = nullptr;
  Vfs* vfs = nullptr;
  Determinism* det = nullptr;

  struct FileHandle {
    std::fstream f;
    bool readable = false;
    bool writable = false;
  };

  std::vector<std::optional<FileHandle>> files;
  uint64_t heap_base = 0;
  uint64_t heap_end = 0;
  uint64_t heap_brk = 0;

  static void set_ok(CpuState& s, uint64_t v);
  static void set_err(CpuState& s, uint64_t err_no);

  bool read_guest_bytes(uint64_t ptr, uint64_t len, std::vector<uint8_t>& out);
  bool read_guest_string(uint64_t ptr, uint64_t len, std::string& out);
  uint64_t alloc_file_slot();
  bool handle_syscall(CpuState& s, uint32_t id, int& exit_code, std::string& err);

  bool sys_write_stdout(CpuState& s);
  bool sys_open(CpuState& s);
  bool sys_read(CpuState& s);
  bool sys_write(CpuState& s);
  bool sys_close(CpuState& s);
  bool sys_seek(CpuState& s);
  bool sys_stat(CpuState& s);
  bool sys_alloc(CpuState& s);
};

} // namespace ps5vm
