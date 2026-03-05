#pragma once

#include <cstdint>
#include <vector>

namespace ps5vm {

enum class Perm : uint8_t { R = 1, W = 2, X = 4 };

struct Region {
  uint64_t base = 0;
  uint64_t size = 0;
  uint8_t perm = 0;
  std::vector<uint8_t> bytes;
};

struct AddressSpace {
  std::vector<Region> regions;

  bool map(uint64_t base, uint64_t size, uint8_t perm);
  bool unmap(uint64_t base, uint64_t size);
  bool protect(uint64_t base, uint64_t size, uint8_t perm);
  uint8_t* translate(uint64_t addr, uint64_t size, uint8_t need_perm);
  const uint8_t* translate(uint64_t addr, uint64_t size, uint8_t need_perm) const;
  Region* find_region(uint64_t addr, uint64_t size);
};

constexpr uint64_t align_up(uint64_t v, uint64_t a) {
  return (v + (a - 1)) & ~(a - 1);
}

} // namespace ps5vm
