#pragma once

#include <string>
#include <string_view>

namespace ps5vm {

struct AssembleOptions {
  std::string output_path;
};

struct AssembleResult {
  std::string error;
};

AssembleResult assemble_file(std::string_view input_path, const AssembleOptions& opt);

} // namespace ps5vm
