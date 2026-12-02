// SPDX-License-Identifier: MIT; Copyright 2026 Andrew D Smith

#ifndef LIB_DOWNLOAD_POLICY_HPP_
#define LIB_DOWNLOAD_POLICY_HPP_

#include "nlohmann/json.hpp"  // IWYU pragma: keep

#include <array>
#include <cstdint>
#include <format>
#include <iostream>
#include <iterator>
#include <map>
#include <string>
#include <string_view>
#include <utility>

namespace transferase {

enum class download_policy_t : std::uint8_t {
  none = 0,
  missing = 1,
  update = 2,
  all = 3,
};

using std::literals::string_view_literals::operator""sv;
static constexpr auto download_policy_t_name = std::array{
  // clang-format off
  "none"sv,
  "missing"sv,
  "update"sv,
  "all"sv,
  // clang-format on
};

[[nodiscard]] inline auto
get_download_policy_message(const download_policy_t p) -> std::string {
  static constexpr auto download_policy_message = std::array{
    // clang-format off
    "no downloads"sv,
    "missing files will be downloaded"sv,
    "download files with updates"sv,
    "download all relevant files"sv,
    // clang-format on
  };
  const auto x = std::to_underlying(p);
  if (x >= std::size(download_policy_message)) {
    return "error";
  }
  const auto &m = download_policy_message[x];
  return std::string(std::cbegin(m), std::cend(m));
}

[[nodiscard]] inline auto
to_string(const download_policy_t p) -> std::string {
  const auto x = std::to_underlying(p);
  if (x >= std::size(download_policy_t_name)) {
    return "error";
  }
  const auto &m = download_policy_t_name[x];
  return std::string(std::cbegin(m), std::cend(m));
}

static const std::map<std::string, download_policy_t> download_policy_lookup{
  // clang-format off
  {"none", download_policy_t::none},
  {"missing", download_policy_t::missing},
  {"update", download_policy_t::update},
  {"all", download_policy_t::all},
  // clang-format on
};

// clang-format off
NLOHMANN_JSON_SERIALIZE_ENUM(download_policy_t, {
    {download_policy_t::none, "none"},
    {download_policy_t::missing, "missing"},
    {download_policy_t::update, "update"},
    {download_policy_t::all, "all"},
  })
// clang-format on

auto
operator<<(std::ostream &o, const download_policy_t &dp) -> std::ostream &;

auto
operator>>(std::istream &in, download_policy_t &dp) -> std::istream &;

}  // namespace transferase

template <>
struct std::formatter<transferase::download_policy_t>
  : std::formatter<std::string> {
  auto
  format(const transferase::download_policy_t &x, auto &ctx) const {
    const auto v = get_download_policy_message(x);
    return std::formatter<std::string>::format(v, ctx);
  }
};

#endif  // LIB_DOWNLOAD_POLICY_HPP_
