#pragma once

#include <cstdint>

namespace ps5vm {

struct Determinism {
  uint64_t seed = 1;
  uint64_t rng = 1;
  uint64_t now_ns = 0;

  explicit Determinism(uint64_t s) : seed(s), rng(s ? s : 1) {}

  uint64_t random_u64() {
    uint64_t x = rng;
    x ^= x >> 12;
    x ^= x << 25;
    x ^= x >> 27;
    rng = x;
    return x * 2685821657736338717ULL;
  }

  uint64_t time_now_ns() const {
    return now_ns;
  }

  void tick(uint64_t delta_ns) {
    now_ns += delta_ns;
  }
};

} // namespace ps5vm
