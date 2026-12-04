// SPDX-License-Identifier: MIT; Copyright 2026 Andrew D Smith

#ifndef LIB_REQUEST_TYPE_CODE_HPP_
#define LIB_REQUEST_TYPE_CODE_HPP_

#include <array>
#include <cstdint>
#include <format>
#include <iterator>
#include <string>
#include <utility>

namespace transferase {

enum class request_type_code : std::uint8_t {
  intervals = 0,
  intervals_covered = 1,
  bins = 2,
  bins_covered = 3,
  windows = 4,
  windows_covered = 5,
};

static constexpr auto request_type_code_names = std::array{
  // clang-format off
  "intervals",
  "intervals_covered",
  "bins",
  "bins_covered",
  "windows",
  "windows_covered",
  // clang-format on
};

static constexpr std::underlying_type_t<request_type_code> n_xfr_request_types =
  std::size(request_type_code_names);

[[nodiscard]] inline auto
to_string(const request_type_code c) -> std::string {
  return std::to_string(std::to_underlying(c));
}

/// For fmtlib formatting
[[nodiscard]] inline auto
format_as(const request_type_code c) -> std::string {
  return std::to_string(std::to_underlying(c));
}

}  // namespace transferase

#endif  // LIB_REQUEST_TYPE_CODE_HPP_
