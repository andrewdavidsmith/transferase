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

#include <unistd.h>  // for gethostname, getpid

#include <spdlog/spdlog.h>

namespace transferase {

[[nodiscard]] static auto
translate_log_levels(const log_level_t lvl) -> spdlog::level::level_enum {
  // clang-format off
  static constexpr auto levels_array = std::array{
    // spdlog::level::trace,
    spdlog::level::debug,
    spdlog::level::info,
    spdlog::level::warn,
    spdlog::level::err,
    spdlog::level::critical,
  };
  // clang-format on
  return levels_array[std::to_underlying(lvl)];
}

[[maybe_unused]] [[nodiscard]] static auto
get_hostname() -> std::string {
  static constexpr std::uint32_t max_hostname_size{256};
  std::string hostname;
  hostname.resize(max_hostname_size);
  if (gethostname(std::data(hostname), max_hostname_size))  // unistd.h
    throw std::system_error(std::make_error_code(std::errc(errno)),
                            "failed to obtain hostname");
  hostname.resize(hostname.find('\0'));
  return hostname;
}

logger::logger(const std::shared_ptr<std::ostream> &log_file,
               [[maybe_unused]] const std::string &appname,
               log_level_t min_log_level) :
  log_file{log_file}, min_log_level{min_log_level} {
  if (log_file == nullptr || !log_file->good()) {
    status = std::make_error_code(std::errc::bad_file_descriptor);
    return;
  }
  spdlog::set_level(translate_log_levels(min_log_level));
  // ADS: full time is: [%Y-%m-%d %H:%M:%S.%e]
  // full original format:
  // std::format("%Y-%m-%d %H:%M:%S {} %n %P %^%l%$ %v", get_hostname());
  spdlog::set_pattern("%Y-%m-%d %H:%M:%S %n %^%l%$ %v");
  // replace default logger name
  spdlog::set_default_logger(spdlog::default_logger()->clone(appname));
}

auto
logger::log_impl(log_level_t the_level, const std::string_view msg) -> void {
  // if (the_level >= min_log_level) {
  switch (the_level) {
  case log_level_t::debug:
    spdlog::debug(msg);
    break;
  case log_level_t::info:
    spdlog::info(msg);
    break;
  case log_level_t::warning:
    spdlog::warn(msg);
    break;
  case log_level_t::error:
    spdlog::error(msg);
    break;
  case log_level_t::critical:
    spdlog::critical(msg);
    break;
  default:
    throw std::runtime_error("failed to identify log level");
  };
  // }
}

}  // namespace transferase
