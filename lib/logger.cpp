// SPDX-License-Identifier: MIT; Copyright 2026 Andrew D Smith

#include "logger.hpp"

#include <array>
#include <cerrno>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>

#include <spdlog/sinks/basic_file_sink.h>
#include <spdlog/spdlog.h>

namespace transferase {

logger::logger(const log_level_t min_log_level, const std::string &appname,
               const std::string &log_file) :
  log_file{log_file}, min_log_level{min_log_level} {
  // ADS: full time is: [%Y-%m-%d %H:%M:%S.%e]
  // full original format:
  // std::format("%Y-%m-%d %H:%M:%S {} %n %P %^%l%$ %v", get_hostname());
  static constexpr auto log_format = R"(%Y-%m-%d %H:%M:%S %n %^%l%$ %v)";
  if (!log_file.empty()) {
    try {
      spdlog::logger loggers(
        appname,
        {std::make_shared<spdlog::sinks::basic_file_sink_mt>(log_file)});
      spdlog::set_default_logger(loggers.clone(appname));
    }
    catch (const spdlog::spdlog_ex &) {
      throw std::runtime_error("failed to initialize log file: " + log_file);
    }
  }
  else {
    // replace default logger name
    spdlog::set_default_logger(spdlog::default_logger()->clone(appname));
  }
  spdlog::set_level(min_log_level);
  spdlog::set_pattern(log_format);
}

}  // namespace transferase
