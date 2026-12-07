// SPDX-License-Identifier: MIT; Copyright 2026 Andrew D Smith

#ifndef LIB_ENVIRONMENT_UTILITIES_HPP_
#define LIB_ENVIRONMENT_UTILITIES_HPP_

#include <string>
#include <string_view>
#include <system_error>
#include <tuple>

namespace transferase {

[[nodiscard]] auto
get_username() -> std::tuple<std::string, std::error_code>;

[[nodiscard]] auto
get_time_as_string() -> std::string;

[[nodiscard]] auto
get_hostname() -> std::tuple<std::string, std::error_code>;

[[nodiscard]] auto
get_version() -> std::string_view;

}  // namespace transferase

#endif  // LIB_ENVIRONMENT_UTILITIES_HPP_
