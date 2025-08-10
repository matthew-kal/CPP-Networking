#pragma once

#include <chrono>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <sstream>
#include <string>

namespace utils {

enum class LogLevel { Debug, Info, Warn, Error };

class Logger {
 public:
  static Logger& instance();

  void set_level(LogLevel level);

  void debug(const std::string& message);
  void info(const std::string& message);
  void warn(const std::string& message);
  void error(const std::string& message);

 private:
  Logger() = default;
  std::mutex mutex_;
  LogLevel level_ = LogLevel::Info;

  void log(LogLevel level, const std::string& message);
  static const char* level_to_string(LogLevel level);
};

}  // namespace utils
