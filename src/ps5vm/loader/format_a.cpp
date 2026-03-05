#include "ps5vm/loader/format_a.h"
#include "ps5vm/utils/binary.h"

namespace ps5vm {

std::optional<FormatA> parse_format_a(const std::vector<uint8_t>& bytes, std::string& err) {
  if (bytes.size() < 4 + 4 + 8 + 4 + 4) {
    err = "file too small";
    return std::nullopt;
  }
  if (!(bytes[0] == 'P' && bytes[1] == '5' && bytes[2] == 'A' && bytes[3] == '0')) {
    err = "bad magic";
    return std::nullopt;
  }
  uint32_t version = read_u32(bytes, 4);
  if (version != 1) {
    err = "unsupported version";
    return std::nullopt;
  }
  uint64_t entry = read_u64(bytes, 8);
  uint32_t code_size = read_u32(bytes, 16);
  uint32_t data_size = read_u32(bytes, 20);
  size_t header = 24;
  if (bytes.size() < header + static_cast<size_t>(code_size) + static_cast<size_t>(data_size)) {
    err = "truncated file";
    return std::nullopt;
  }
  FormatA a;
  a.entry_pc = entry;
  a.code.assign(bytes.begin() + static_cast<std::ptrdiff_t>(header),
                bytes.begin() + static_cast<std::ptrdiff_t>(header + static_cast<size_t>(code_size)));
  a.data.assign(bytes.begin() + static_cast<std::ptrdiff_t>(header + static_cast<size_t>(code_size)),
                bytes.begin() + static_cast<std::ptrdiff_t>(header + static_cast<size_t>(code_size) + static_cast<size_t>(data_size)));
  if (a.entry_pc >= a.code.size()) {
    err = "entry out of range";
    return std::nullopt;
  }
  return a;
}

} // namespace ps5vm
