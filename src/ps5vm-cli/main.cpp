#include "ps5vm/ps5vm.h"

#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace {

ps5vm::LogLevel parse_level(std::string_view s) {
  if (s == "error") return ps5vm::LogLevel::LogError;
  if (s == "warn") return ps5vm::LogLevel::LogWarn;
  if (s == "info") return ps5vm::LogLevel::LogInfo;
  if (s == "debug") return ps5vm::LogLevel::LogDebug;
  if (s == "trace") return ps5vm::LogLevel::LogTrace;
  return ps5vm::LogLevel::LogInfo;
}

void usage() {
  std::cout << "ps5vm-cli run <file.p5a> [--root <dir>] [--log <error|warn|info|debug|trace>] [--seed <n>]\n";
}

}

int main(int argc, char** argv) {
  std::vector<std::string> args;
  args.reserve(static_cast<size_t>(argc));
  for (int i = 0; i < argc; i++) args.emplace_back(argv[i] ? argv[i] : "");
  if (args.size() < 3) {
    usage();
    return 2;
  }
  if (args[1] != "run") {
    usage();
    return 2;
  }

  ps5vm::RunOptions opt;
  opt.vfs_root = std::filesystem::current_path().string();
  std::string file = args[2];

  for (size_t i = 3; i < args.size(); i++) {
    if (args[i] == "--root" && i + 1 < args.size()) {
      opt.vfs_root = args[++i];
      continue;
    }
    if (args[i] == "--log" && i + 1 < args.size()) {
      opt.log_level = parse_level(args[++i]);
      continue;
    }
    if (args[i] == "--seed" && i + 1 < args.size()) {
      opt.seed = std::strtoull(args[++i].c_str(), nullptr, 10);
      continue;
    }
    std::cout << "unknown option: " << args[i] << "\n";
    usage();
    return 2;
  }

  auto rr = ps5vm::run_file(file, opt);
  if (!rr.error.empty()) {
    std::cout << "error: " << rr.error << "\n";
  }
  return rr.exit_code;
}

