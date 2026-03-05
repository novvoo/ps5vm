#include "ps5vm/pal/vfs.h"

#include <algorithm>

namespace ps5vm {

Vfs::Vfs(std::string_view root_dir) {
  std::error_code ec;
  auto p = std::filesystem::path(root_dir);
  root = std::filesystem::weakly_canonical(p, ec);
  if (ec) {
    std::error_code ec2;
    root = std::filesystem::absolute(p, ec2);
    if (ec2) root = std::filesystem::current_path();
  }
}

std::optional<std::filesystem::path> Vfs::resolve(std::string_view guest_path) const {
  std::string p(guest_path);
  if (p.empty()) return std::nullopt;
  if (p[0] == '/') p.erase(p.begin());
  std::filesystem::path rel = std::filesystem::path(p);
  if (rel.is_absolute()) return std::nullopt;
  std::error_code ec;
  std::filesystem::path abs = std::filesystem::weakly_canonical(root / rel, ec);
  if (ec) return std::nullopt;
  auto abs_s = abs.native();
  auto root_s = root.native();
  if (abs_s.size() < root_s.size()) return std::nullopt;
  if (!std::equal(root_s.begin(), root_s.end(), abs_s.begin())) return std::nullopt;
  return abs;
}

} // namespace ps5vm
