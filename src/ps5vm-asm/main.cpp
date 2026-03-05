#include "ps5vm/ps5vm.h"

#include <iostream>
#include <string>
#include <vector>

namespace {

void usage() {
  std::cout << "ps5vm-asm <input.p5s> -o <output.p5a>\n";
}

}

int main(int argc, char** argv) {
  std::vector<std::string> args;
  args.reserve(static_cast<size_t>(argc));
  for (int i = 0; i < argc; i++) args.emplace_back(argv[i] ? argv[i] : "");
  if (args.size() < 4) {
    usage();
    return 2;
  }
  std::string input = args[1];
  std::string out;
  for (size_t i = 2; i < args.size(); i++) {
    if (args[i] == "-o" && i + 1 < args.size()) {
      out = args[++i];
      continue;
    }
    std::cout << "unknown option: " << args[i] << "\n";
    usage();
    return 2;
  }
  if (out.empty()) {
    usage();
    return 2;
  }
  ps5vm::AssembleOptions opt;
  opt.output_path = out;
  auto r = ps5vm::assemble_file(input, opt);
  if (!r.error.empty()) {
    std::cout << "error: " << r.error << "\n";
    return 1;
  }
  return 0;
}

