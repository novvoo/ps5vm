#include "ps5vm/kernel/kernel.h"
#include <algorithm>
#include <limits>
#include <iostream>
#include <system_error>

namespace ps5vm {

void Kernel::set_ok(CpuState& s, uint64_t v) {
  s.r[0] = v;
  s.r[6] = 0;
}

void Kernel::set_err(CpuState& s, uint64_t err_no) {
  s.r[0] = std::numeric_limits<uint64_t>::max();
  s.r[6] = err_no;
}

bool Kernel::read_guest_bytes(uint64_t ptr, uint64_t len, std::vector<uint8_t>& out) {
  if (len > (1u << 20)) return false;
  const uint8_t* p = as->translate(ptr, len, static_cast<uint8_t>(Perm::R));
  if (!p) return false;
  out.assign(p, p + static_cast<size_t>(len));
  return true;
}

bool Kernel::read_guest_string(uint64_t ptr, uint64_t len, std::string& out) {
  std::vector<uint8_t> tmp;
  if (!read_guest_bytes(ptr, len, tmp)) return false;
  out.assign(reinterpret_cast<const char*>(tmp.data()), tmp.size());
  return true;
}

uint64_t Kernel::alloc_file_slot() {
  for (size_t i = 0; i < files.size(); i++) {
    if (!files[i].has_value()) return static_cast<uint64_t>(i);
  }
  files.push_back(std::nullopt);
  return static_cast<uint64_t>(files.size() - 1);
}

bool Kernel::handle_syscall(CpuState& s, uint32_t id, int& exit_code, std::string& err) {
  switch (id) {
    case 1:
      return sys_write_stdout(s);
    case 2:
      exit_code = static_cast<int>(s.r[0] & 0x7FFFFFFF);
      return false;
    case 3:
      set_ok(s, det->time_now_ns());
      return true;
    case 4:
      set_ok(s, det->random_u64());
      return true;
    case 10:
      return sys_open(s);
    case 11:
      return sys_read(s);
    case 12:
      return sys_write(s);
    case 13:
      return sys_close(s);
    case 14:
      return sys_seek(s);
    case 15:
      return sys_stat(s);
    case 20:
      return sys_alloc(s);
    default:
      set_err(s, 95);
      return true;
  }
}

bool Kernel::sys_write_stdout(CpuState& s) {
  uint64_t ptr = s.r[0];
  uint64_t len = s.r[1];
  if (len > (1u << 20)) {
    set_err(s, 22);
    return true;
  }
  const uint8_t* p = as->translate(ptr, len, static_cast<uint8_t>(Perm::R));
  if (!p) {
    set_err(s, 14);
    return true;
  }
  std::cout.write(reinterpret_cast<const char*>(p), static_cast<std::streamsize>(len));
  std::cout.flush();
  set_ok(s, len);
  return true;
}

bool Kernel::sys_open(CpuState& s) {
  uint64_t path_ptr = s.r[0];
  uint64_t path_len = s.r[1];
  uint64_t flags = s.r[2];
  std::string guest_path;
  if (!read_guest_string(path_ptr, path_len, guest_path)) {
    set_err(s, 14);
    return true;
  }
  auto resolved = vfs->resolve(guest_path);
  if (!resolved) {
    set_err(s, 13);
    return true;
  }

  bool writable = (flags & 1) != 0;
  bool readable = !writable || (flags & 16) != 0;
  bool create = (flags & 2) != 0;
  bool trunc = (flags & 4) != 0;
  bool app = (flags & 8) != 0;

  std::ios::openmode mode = std::ios::binary;
  if (readable) mode |= std::ios::in;
  if (writable || create) mode |= std::ios::out;
  if (trunc) mode |= std::ios::trunc;
  if (app) mode |= std::ios::app;

  FileHandle fh;
  fh.readable = readable;
  fh.writable = writable || create;
  fh.f.open(*resolved, mode);
  if (!fh.f.is_open()) {
    set_err(s, 2);
    return true;
  }
  uint64_t h = alloc_file_slot();
  files[static_cast<size_t>(h)] = std::move(fh);
  set_ok(s, h);
  return true;
}

bool Kernel::sys_read(CpuState& s) {
  uint64_t h = s.r[0];
  uint64_t buf_ptr = s.r[1];
  uint64_t len = s.r[2];
  if (h >= files.size() || !files[static_cast<size_t>(h)].has_value()) {
    set_err(s, 9);
    return true;
  }
  auto& fh = *files[static_cast<size_t>(h)];
  if (!fh.readable) {
    set_err(s, 9);
    return true;
  }
  if (len > (1u << 20)) {
    set_err(s, 22);
    return true;
  }
  uint8_t* p = as->translate(buf_ptr, len, static_cast<uint8_t>(Perm::W));
  if (!p) {
    set_err(s, 14);
    return true;
  }
  fh.f.read(reinterpret_cast<char*>(p), static_cast<std::streamsize>(len));
  std::streamsize n = fh.f.gcount();
  if (n < 0) n = 0;
  set_ok(s, static_cast<uint64_t>(n));
  return true;
}

bool Kernel::sys_write(CpuState& s) {
  uint64_t h = s.r[0];
  uint64_t buf_ptr = s.r[1];
  uint64_t len = s.r[2];
  if (h >= files.size() || !files[static_cast<size_t>(h)].has_value()) {
    set_err(s, 9);
    return true;
  }
  auto& fh = *files[static_cast<size_t>(h)];
  if (!fh.writable) {
    set_err(s, 9);
    return true;
  }
  if (len > (1u << 20)) {
    set_err(s, 22);
    return true;
  }
  const uint8_t* p = as->translate(buf_ptr, len, static_cast<uint8_t>(Perm::R));
  if (!p) {
    set_err(s, 14);
    return true;
  }
  fh.f.write(reinterpret_cast<const char*>(p), static_cast<std::streamsize>(len));
  if (!fh.f) {
    set_err(s, 5);
    return true;
  }
  set_ok(s, len);
  return true;
}

bool Kernel::sys_close(CpuState& s) {
  uint64_t h = s.r[0];
  if (h >= files.size() || !files[static_cast<size_t>(h)].has_value()) {
    set_err(s, 9);
    return true;
  }
  auto& fh = *files[static_cast<size_t>(h)];
  fh.f.close();
  files[static_cast<size_t>(h)] = std::nullopt;
  set_ok(s, 0);
  return true;
}

bool Kernel::sys_seek(CpuState& s) {
  uint64_t h = s.r[0];
  int64_t off = static_cast<int64_t>(s.r[1]);
  uint64_t whence = s.r[2];
  if (h >= files.size() || !files[static_cast<size_t>(h)].has_value()) {
    set_err(s, 9);
    return true;
  }
  auto& fh = *files[static_cast<size_t>(h)];
  std::ios_base::seekdir dir = std::ios::beg;
  if (whence == 1) dir = std::ios::cur;
  else if (whence == 2) dir = std::ios::end;
  else if (whence != 0) {
    set_err(s, 22);
    return true;
  }
  if (fh.readable) fh.f.seekg(off, dir);
  if (fh.writable) fh.f.seekp(off, dir);
  if (!fh.f) {
    set_err(s, 22);
    return true;
  }
  std::streampos p = fh.readable ? fh.f.tellg() : fh.f.tellp();
  if (p < 0) {
    set_err(s, 22);
    return true;
  }
  set_ok(s, static_cast<uint64_t>(p));
  return true;
}

bool Kernel::sys_stat(CpuState& s) {
  uint64_t path_ptr = s.r[0];
  uint64_t path_len = s.r[1];
  std::string guest_path;
  if (!read_guest_string(path_ptr, path_len, guest_path)) {
    set_err(s, 14);
    return true;
  }
  auto resolved = vfs->resolve(guest_path);
  if (!resolved) {
    set_err(s, 2);
    return true;
  }
  std::error_code ec;
  uintmax_t size = std::filesystem::file_size(*resolved, ec);
  if (ec) {
    set_err(s, 5);
    return true;
  }
  set_ok(s, static_cast<uint64_t>(size));
  return true;
}

bool Kernel::sys_alloc(CpuState& s) {
  uint64_t size = s.r[0];
  if (size == 0) {
    set_ok(s, heap_brk);
    return true;
  }
  if (size > (1u << 28)) {
    set_err(s, 12);
    return true;
  }
  uint64_t aligned = align_up(size, 16);
  if (heap_brk < heap_base || heap_end < heap_base) {
    set_err(s, 12);
    return true;
  }
  if (heap_brk + aligned > heap_end) {
    set_err(s, 12);
    return true;
  }
  uint64_t out = heap_brk;
  heap_brk += aligned;
  set_ok(s, out);
  return true;
}

} // namespace ps5vm
