// SPDX-License-Identifier: MIT; Copyright 2026 Andrew D Smith

#ifndef LIB_LOGGER_HPP_
#define LIB_LOGGER_HPP_

#include "format_error_code.hpp"  // IWYU pragma: keep
#include "nlohmann/json.hpp"      // IWYU pragma: keep

#include <spdlog/spdlog.h>

#include <array>
#include <cassert>
#include <cstdint>  // std::uint32_t
#include <format>
#include <iostream>
#include <map>
#include <memory>
#include <ranges>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <tuple>    // IWYU pragma: keep
#include <utility>  // std::to_underlying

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

enum class log_level_t : std::uint8_t {
  debug,
  info,
  warning,
  error,
  critical,
};

static const std::map<std::string, log_level_t> str_to_level{
  // clang-format off
  {"debug", log_level_t::debug},
  {"info", log_level_t::info},
  {"warning", log_level_t::warning},
  {"error", log_level_t::error},
  {"critical", log_level_t::critical},
  // clang-format on
};

// clang-format off
NLOHMANN_JSON_SERIALIZE_ENUM(log_level_t, {
    {log_level_t::debug, "debug"},
    {log_level_t::info, "info"},
    {log_level_t::warning, "warning"},
    {log_level_t::error, "error"},
    {log_level_t::critical, "critical"},
  })
// clang-format on

using std::literals::string_view_literals::operator""sv;
static constexpr auto level_name = std::array{
  // clang-format off
  "debug"sv,
  "info"sv,
  "warning"sv,
  "error"sv,
  "critical"sv,
  // clang-format on
};

static constexpr auto log_level_help_str =
  "{debug, info, warning, error, critical}";

using std::literals::string_literals::operator""s;
static constexpr auto level_name_str = std::array{
  // clang-format off
  "debug"s,
  "info"s,
  "warning"s,
  "error"s,
  "critical"s,
  // clang-format on
};

[[nodiscard]] constexpr auto
to_name(const log_level_t l) -> const std::string_view {
  return level_name[std::to_underlying(l)];
}

inline auto
operator<<(std::ostream &o, const log_level_t &l) -> std::ostream & {
  return o << std::to_underlying(l);
}

inline auto
operator>>(std::istream &in, log_level_t &l) -> std::istream & {
  // ADS: for parsing cli-specified level
  std::string tmp;
  if (!(in >> tmp))
    return in;
  // for (const auto [idx, name] : std::views::enumerate(level_name))
  std::uint32_t idx = 0;
  for (const auto name : level_name) {
    if (tmp == name) {
      l = static_cast<log_level_t>(idx);
      return in;
    }
    ++idx;
  }
  in.setstate(std::ios::failbit);
  return in;
}

[[nodiscard]] inline auto
shared_from_cout() -> std::shared_ptr<std::ostream> {
  return std::make_shared<std::ostream>(std::cout.rdbuf());
}

class logger {
public:
  static constexpr log_level_t default_level{log_level_t::info};

  static auto
  instance(const std::shared_ptr<std::ostream> &log_file_ptr = nullptr,
           const std::string &appname = "",
           log_level_t min_log_level = log_level_t::debug) -> logger & {
    static logger fl(log_file_ptr, appname, min_log_level);
    assert(fl.log_file != nullptr || log_file_ptr != nullptr);
    return fl;
  }

  [[nodiscard]] auto
  get_status() const -> std::error_code {
    return status;
  }

  [[nodiscard]] static auto
  set_level(const log_level_t lvl) noexcept {
    instance().min_log_level = lvl;
  }

  [[nodiscard]] static auto
  get_level() noexcept -> std::string {
    return level_name_str[std::to_underlying(instance().min_log_level)];
  }

  operator bool() const { return status ? false : true; }

  auto
  debug(const std::string_view message) -> void {
    spdlog::debug(message);
  }

  auto
  info(const std::string_view message) -> void {
    spdlog::info(message);
  }

  auto
  warning(const std::string_view message) -> void {
    spdlog::warn(message);
  }

  auto
  error(const std::string_view message) -> void {
    spdlog::error(message);
  }

  auto
  critical(const std::string_view message) -> void {
    spdlog::critical(message);
  }

  template <typename... Args>
  auto
  debug(const std::string_view fmt_str,  // cppcheck-suppress[functionStatic]
        Args &&...args) -> void {
    spdlog::debug(std::vformat(fmt_str, std::make_format_args(args...)));
  }

  template <typename... Args>
  auto
  info(const std::string_view fmt_str,  // cppcheck-suppress[functionStatic]
       Args &&...args) -> void {
    spdlog::info(std::vformat(fmt_str, std::make_format_args(args...)));
  }

  template <typename... Args>
  auto
  warning(const std::string_view fmt_str,  // cppcheck-suppress[functionStatic]
          Args &&...args) -> void {
    spdlog::info(std::vformat(fmt_str, std::make_format_args(args...)));
  }

  template <typename... Args>
  auto
  error(const std::string_view fmt_str,  // cppcheck-suppress[functionStatic]
        Args &&...args) -> void {
    spdlog::info(std::vformat(fmt_str, std::make_format_args(args...)));
  }

  template <typename... Args>
  auto
  critical(const std::string_view fmt_str,  // cppcheck-suppress[functionStatic]
           Args &&...args) -> void {
    spdlog::info(std::vformat(fmt_str, std::make_format_args(args...)));
  }

  auto
  log_impl(log_level_t the_level, const std::string_view msg) -> void;

  template <log_level_t the_level>
  auto
  log(const std::string_view msg) -> void {
    log_impl(the_level, msg);
  }

  template <log_level_t the_level, typename... Args>
  auto
  log(const std::string_view fmt_str, Args &&...args) -> void {
    log_impl(the_level, std::vformat(fmt_str, std::make_format_args(args...)));
  }

private:
  std::shared_ptr<std::ostream> log_file{nullptr};
  log_level_t min_log_level{};
  std::error_code status{};

  logger(const std::shared_ptr<std::ostream> &log_file,
         const std::string &appname,
         log_level_t min_log_level = log_level_t::info);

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
to_string(const transferase::log_level_t l) -> std::string {
  const auto u = std::to_underlying(l);
  return transferase::level_name_str[u];
}

template <>
struct std::formatter<transferase::log_level_t> : std::formatter<std::string> {
  auto
  format(const transferase::log_level_t &x, auto &ctx) const {
    const auto u = std::to_underlying(x);
    return std::formatter<std::string>::format(transferase::level_name_str[u],
                                               ctx);
  }
};

#endif  // LIB_LOGGER_HPP_
