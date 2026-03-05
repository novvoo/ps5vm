#pragma once

#include <cstdint>
#include <vector>

namespace ps5vm {

inline uint32_t read_u32(const std::vector<uint8_t>& b, size_t off) {
  return static_cast<uint32_t>(b[off]) | (static_cast<uint32_t>(b[off + 1]) << 8) | (static_cast<uint32_t>(b[off + 2]) << 16) |
         (static_cast<uint32_t>(b[off + 3]) << 24);
}

inline uint64_t read_u64(const std::vector<uint8_t>& b, size_t off) {
  uint64_t lo = read_u32(b, off);
  uint64_t hi = read_u32(b, off + 4);
  return lo | (hi << 32);
}

inline uint64_t read_u64_le(const uint8_t* p) {
  uint64_t b0 = p[0];
  uint64_t b1 = p[1];
  uint64_t b2 = p[2];
  uint64_t b3 = p[3];
  uint64_t b4 = p[4];
  uint64_t b5 = p[5];
  uint64_t b6 = p[6];
  uint64_t b7 = p[7];
  return b0 | (b1 << 8) | (b2 << 16) | (b3 << 24) | (b4 << 32) | (b5 << 40) | (b6 << 48) | (b7 << 56);
}

inline void write_u32(std::vector<uint8_t>& out, uint32_t v) {
  out.push_back(static_cast<uint8_t>(v & 0xFF));
  out.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
  out.push_back(static_cast<uint8_t>((v >> 16) & 0xFF));
  out.push_back(static_cast<uint8_t>((v >> 24) & 0xFF));
}

inline void write_u64(std::vector<uint8_t>& out, uint64_t v) {
  write_u32(out, static_cast<uint32_t>(v & 0xFFFFFFFFULL));
  write_u32(out, static_cast<uint32_t>((v >> 32) & 0xFFFFFFFFULL));
}

} // namespace ps5vm
