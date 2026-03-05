#pragma once

#include <cctype>
#include <string>
#include <string_view>
#include <vector>

namespace ps5vm {

inline std::vector<std::string> split_lines(const std::string& s) {
  std::vector<std::string> out;
  std::string cur;
  for (char c : s) {
    if (c == '\n') {
      if (!cur.empty() && cur.back() == '\r') cur.pop_back();
      out.push_back(cur);
      cur.clear();
    } else {
      cur.push_back(c);
    }
  }
  if (!cur.empty()) out.push_back(cur);
  return out;
}

inline std::string trim(std::string_view v) {
  size_t b = 0;
  while (b < v.size() && std::isspace(static_cast<unsigned char>(v[b]))) b++;
  size_t e = v.size();
  while (e > b && std::isspace(static_cast<unsigned char>(v[e - 1]))) e--;
  return std::string(v.substr(b, e - b));
}

} // namespace ps5vm
