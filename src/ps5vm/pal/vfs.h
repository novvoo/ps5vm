#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace ps5vm {

struct Vfs {
  std::filesystem::path root;

  explicit Vfs(std::string_view root_dir);

  std::optional<std::filesystem::path> resolve(std::string_view guest_path) const;
};

} // namespace ps5vm
