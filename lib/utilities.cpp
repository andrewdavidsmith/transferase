// SPDX-License-Identifier: MIT; Copyright 2026 Andrew D Smith

#include "utilities.hpp"
#include "logger.hpp"  // IWYU pragma: keep

#include <spdlog/spdlog.h>

#include <filesystem>
#include <string>
#include <tuple>

[[nodiscard]] auto
split_equals(const std::string &line, std::error_code &error) noexcept
  -> std::tuple<std::string, std::string> {
  const auto key_ok = [](const unsigned char x) { return std::isgraph(x); };
  static constexpr auto delim = '=';
  const auto eq_pos = line.find(delim);
  if (eq_pos >= std::size(line)) {
    error = std::make_error_code(std::errc::invalid_argument);
    return {std::string{}, std::string{}};
  }
  const std::string key{rlstrip(line.substr(0, eq_pos))};
  if (!std::ranges::all_of(key, key_ok)) {
    error = std::make_error_code(std::errc::invalid_argument);
    return {std::string{}, std::string{}};
  }
  const std::string value{rlstrip(line.substr(eq_pos + 1))};
  if (std::size(key) == 0 || std::size(value) == 0) {
    error = std::make_error_code(std::errc::invalid_argument);
    return {std::string{}, std::string{}};
  }
  return {key, value};
}

auto
validate_output_directory(const std::string &dirname, std::error_code &error)
  -> void {
  const bool dir_exists = std::filesystem::exists(dirname, error);
  if (error) {
    spdlog::error("Filesystem error {}: {}", dirname, error.message());
    return;
  }
  if (!dir_exists) {
    const bool dirs_ok = std::filesystem::create_directories(dirname, error);
    if (error) {
      spdlog::error("Failed to create directory {}: {}", dirname,
                    error.message());
      return;
    }
    const auto status = dirs_ok ? "created" : "exists";
    spdlog::debug("Output directory {}: {}", dirname, status);
  }
}
