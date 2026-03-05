#include "ps5vm/mem/address_space.h"

#include <algorithm>

namespace ps5vm {

bool AddressSpace::map(uint64_t base, uint64_t size, uint8_t perm) {
  if (size == 0) return false;
  uint64_t end = base + size;
  for (const auto& r : regions) {
    uint64_t re = r.base + r.size;
    if (!(end <= r.base || base >= re)) return false;
  }
  Region r;
  r.base = base;
  r.size = size;
  r.perm = perm;
  r.bytes.resize(static_cast<size_t>(size));
  regions.push_back(std::move(r));
  std::sort(regions.begin(), regions.end(), [](const Region& a, const Region& b) { return a.base < b.base; });
  return true;
}

bool AddressSpace::unmap(uint64_t base, uint64_t size) {
  if (size == 0) return false;
  for (auto it = regions.begin(); it != regions.end(); ++it) {
    if (it->base == base && it->size == size) {
      regions.erase(it);
      return true;
    }
  }
  return false;
}

bool AddressSpace::protect(uint64_t base, uint64_t size, uint8_t perm) {
  auto* r = find_region(base, size);
  if (!r) return false;
  r->perm = perm;
  return true;
}

uint8_t* AddressSpace::translate(uint64_t addr, uint64_t size, uint8_t need_perm) {
  auto* r = find_region(addr, size);
  if (!r) return nullptr;
  if ((r->perm & need_perm) != need_perm) return nullptr;
  uint64_t off = addr - r->base;
  return r->bytes.data() + static_cast<size_t>(off);
}

const uint8_t* AddressSpace::translate(uint64_t addr, uint64_t size, uint8_t need_perm) const {
  return const_cast<AddressSpace*>(this)->translate(addr, size, need_perm);
}

Region* AddressSpace::find_region(uint64_t addr, uint64_t size) {
  if (size == 0) return nullptr;
  uint64_t end = addr + size;
  for (auto& r : regions) {
    uint64_t re = r.base + r.size;
    if (addr >= r.base && end <= re) return &r;
  }
  return nullptr;
}

} // namespace ps5vm
