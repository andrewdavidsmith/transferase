// SPDX-License-Identifier: MIT; Copyright 2026 Andrew D Smith

#ifndef LIB_LOGGER_HPP_
#define LIB_LOGGER_HPP_

#include "nlohmann/json.hpp"  // IWYU pragma: keep
#include "spdlog/spdlog.h"

#include <array>
#include <format>
#include <iostream>
#include <iterator>
#include <map>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <utility>

using log_level_t = spdlog::level::level_enum;

namespace transferase {

/*
  ADS: original format
  - date (YYYY-MM-DD)
  - time (HH:MM:SS)
  - hostname
  - appname
  - process id
  - log level
  - message
  udpated format
  - date (YYYY-MM-DD)
  - time (HH:MM:SS)
  - appname
  - log level
  - message
*/

static const std::map<std::string, log_level_t> str_to_level{
  // clang-format off
  {"trace", log_level_t::trace},
  {"debug", log_level_t::debug},
  {"info", log_level_t::info},
  {"warning", log_level_t::warn},
  {"error", log_level_t::err},
  {"critical", log_level_t::critical},
  {"off", log_level_t::off},
  // clang-format on
};

using std::literals::string_view_literals::operator""sv;
static constexpr auto level_name_array = std::array{
  // clang-format off
  "trace"sv,
  "debug"sv,
  "info"sv,
  "warning"sv,
  "error"sv,
  "critical"sv,
  "off"sv,
  // clang-format on
};
static constexpr auto level_name = std::span(level_name_array);

static constexpr auto log_level_help_str =
  "{trace, debug, info, warn, err, critical, off}";

class logger {
public:
  static constexpr auto default_level{log_level_t::info};

  static auto
  instance(log_level_t min_log_level = log_level_t::info,
           const std::string &appname = "",
           const std::string &log_file = "") -> logger & {
    static logger l(min_log_level, appname, log_file);
    return l;
  }

  static auto
  set_level(const log_level_t l) {
    spdlog::set_level(l);
  }

  [[nodiscard]] static auto
  get_level() -> std::string {
    const auto u = std::to_underlying(spdlog::get_level());
    const auto s = level_name[u];
    return std::string(std::cbegin(s), std::cend(s));
  }

private:
  logger(const log_level_t min_log_level, const std::string &appname,
         const std::string &log_file);

  logger(const logger &) = delete;
  auto
  operator=(const logger &) -> logger & = delete;
  logger() = default;
  ~logger() = default;
};  // struct logger

auto
log_args(std::ranges::input_range auto &&key_value_pairs) {
  for (auto &&[k, v] : key_value_pairs)
    spdlog::debug("{}: {}", k, v);
}

}  // namespace transferase

[[nodiscard]] inline auto
to_string(const log_level_t l) -> std::string {
  const auto u = std::to_underlying(l);
  const auto s = transferase::level_name[u];
  return std::string(std::cbegin(s), std::cend(s));
}

template <> struct std::formatter<log_level_t> : std::formatter<std::string> {
  auto
  format(const log_level_t &x, auto &ctx) const {
    return std::formatter<std::string>::format(to_string(x), ctx);
  }
};

// ADS: formatter for error codes
template <>
struct std::formatter<std::error_code> : std::formatter<std::string> {
  auto
  format(const std::error_code &x, auto &ctx) const {
    return std::formatter<std::string>::format(x.message(), ctx);
  }
};

template <>
struct fmt::formatter<std::error_code> : fmt::formatter<std::string> {
  /// For fmtlib formatting, and because we can't modify std
  auto
  format(const std::error_code &e, auto &ctx) const {
    return fmt::formatter<std::string>::format(e.message(), ctx);
  }
};

namespace spdlog {
namespace level {
// clang-format off
NLOHMANN_JSON_SERIALIZE_ENUM(level::level_enum, {
  {level::level_enum::trace, "trace"},
  {level::level_enum::debug, "debug"},
  {level::level_enum::info, "info"},
  {level::level_enum::warn, "warning"},
  {level::level_enum::err, "error"},
  {level::level_enum::critical, "critical"},
  {level::level_enum::off, "off"},
})
// clang-format on

/// For fmtlib formatting
[[nodiscard]] inline auto
format_as(const level_enum l) -> std::string {
  return std::format("{}", l);
}
}  // namespace level
}  // namespace spdlog

#endif  // LIB_LOGGER_HPP_
