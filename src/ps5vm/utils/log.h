#pragma once

#include <cstdint>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>

namespace ps5vm {

enum class LogLevel : uint8_t { LogError = 0, LogWarn = 1, LogInfo = 2, LogDebug = 3, LogTrace = 4 };

struct Logger {
  LogLevel level = LogLevel::LogInfo;

  void log(LogLevel lv, std::string_view module, std::string_view msg) const {
    if (static_cast<uint8_t>(lv) > static_cast<uint8_t>(level)) return;
    std::string_view tag = "INFO";
    if (lv == LogLevel::LogError) tag = "ERROR";
    else if (lv == LogLevel::LogWarn) tag = "WARN";
    else if (lv == LogLevel::LogDebug) tag = "DEBUG";
    else if (lv == LogLevel::LogTrace) tag = "TRACE";
    std::cout << "[" << tag << "][" << module << "] " << msg << "\n";
  }

  template <class... T>
  void logf(LogLevel lv, std::string_view module, const T&... parts) const {
    if (static_cast<uint8_t>(lv) > static_cast<uint8_t>(level)) return;
    std::ostringstream oss;
    int dummy[] = {0, (void(oss << parts), 0)...};
    (void)dummy;
    log(lv, module, oss.str());
  }
};

} // namespace ps5vm
