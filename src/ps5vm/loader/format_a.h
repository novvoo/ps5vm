#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace ps5vm {

struct FormatA {
  uint64_t entry_pc = 0;
  std::vector<uint8_t> code;
  std::vector<uint8_t> data;
};

std::optional<FormatA> parse_format_a(const std::vector<uint8_t>& bytes, std::string& err);

} // namespace ps5vm
