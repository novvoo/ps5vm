#pragma once

#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ps5vm {

inline std::optional<std::vector<uint8_t>> read_all_bytes(std::string_view path, std::string& err) {
  std::ifstream f(std::filesystem::path(path), std::ios::binary);
  if (!f) {
    err = "failed to open file";
    return std::nullopt;
  }
  f.seekg(0, std::ios::end);
  auto size = f.tellg();
  if (size < 0) {
    err = "failed to read file size";
    return std::nullopt;
  }
  std::vector<uint8_t> bytes(static_cast<size_t>(size));
  f.seekg(0, std::ios::beg);
  if (!bytes.empty()) f.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
  if (!f && !bytes.empty()) {
    err = "failed to read file";
    return std::nullopt;
  }
  return bytes;
}

} // namespace ps5vm
