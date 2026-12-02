// SPDX-License-Identifier: MIT; Copyright 2026 Andrew D Smith

#include "response.hpp"

#include "server_error_code.hpp"

#include <config.h>

#include <algorithm>
#include <cassert>
#include <charconv>
#include <format>
#include <ranges>  // IWYU pragma: keep
#include <string>
#include <type_traits>

namespace transferase {

[[nodiscard]] auto
compose(std::span<char> buffer, const response_header &hdr) noexcept
  -> std::error_code {
  // [[nodiscard]] auto
  // compose(char *first, const char *last, const response_header &hdr) noexcept
  //   -> std::error_code {
  // ADS: use to_chars here
  const auto s = std::format("{}\t{}\t{}\t{}\t{}\n", hdr.status.value(),
                             VERSION, hdr.cols, hdr.rows, hdr.n_bytes);
  assert(std::ranges::ssize(s) < std::ssize(buffer));
  const auto data_end =
    std::ranges::copy(s, std::begin(buffer));  // in_out_result
  if (data_end.out == std::cend(buffer))
    return std::make_error_code(std::errc::result_out_of_range);
  return std::error_code{};
}

[[nodiscard]] auto
parse(const std::span<const char> buffer, response_header &hdr) noexcept
  -> std::error_code {
  // [[nodiscard]] auto
  // parse(const char *first, const char *last, response_header &hdr) noexcept
  //   -> std::error_code {
  static constexpr auto delim = '\t';
  static constexpr auto term = '\n';

  auto cursor = std::cbegin(buffer);
  const auto last = std::to_address(std::cend(buffer));

  // status
  std::underlying_type_t<server_error_code> tmp{};
  {
    const auto [ptr, ec] = std::from_chars(std::to_address(cursor), last, tmp);
    if (ec != std::errc{})
      return server_error_code::server_failure;
    cursor += std::distance(std::to_address(cursor), ptr);
  }
  hdr.status = static_cast<server_error_code>(tmp);
  if (*cursor != delim)
    return server_error_code::server_failure;
  ++cursor;

  // version
  const auto ver_end = std::find(cursor, std::cend(buffer), delim);
  if (*ver_end != delim)
    return server_error_code::server_failure;
  hdr.xfr_version = std::string{cursor, ver_end};
  cursor = ver_end;
  ++cursor;

  // response cols
  {
    const auto [ptr, ec] =
      std::from_chars(std::to_address(cursor), last, hdr.cols);
    if (ec != std::errc{})
      return server_error_code::server_failure;
    cursor += std::distance(std::to_address(cursor), ptr);
  }
  if (*cursor != delim)
    return server_error_code::server_failure;
  ++cursor;

  // response rows
  {
    const auto [ptr, ec] =
      std::from_chars(std::to_address(cursor), last, hdr.rows);
    if (ec != std::errc{})
      return server_error_code::server_failure;
    cursor += std::distance(std::to_address(cursor), ptr);
  }
  ++cursor;

  // response n_bytes
  {
    const auto [ptr, ec] =
      std::from_chars(std::to_address(cursor), last, hdr.n_bytes);
    if (ec != std::errc{})
      return server_error_code::server_failure;
    cursor += std::distance(std::to_address(cursor), ptr);
  }

  // terminator
  if (*cursor != term)
    return server_error_code::server_failure;
  ++cursor;

  return server_error_code::ok;
}

[[nodiscard]] auto
compose(
  response_header_buffer &buf,  // cppcheck-suppress constParameterReference
  const response_header &hdr) noexcept -> std::error_code {
  return compose(std::span(std::data(buf), resp_hdr_sz), hdr);
}

[[nodiscard]] auto
parse(const response_header_buffer &buf, response_header &hdr) noexcept
  -> std::error_code {
  return parse(std::span(std::data(buf), resp_hdr_sz), hdr);
}

[[nodiscard]] auto
response_header::summary() const noexcept -> std::string {
  static constexpr auto fmt =
    R"({{"{}": "{}", "VERSION": "{}", "cols": {}, "rows": {}, "n_bytes": {}}})";
  return std::format(fmt, status.category().name(), status.message(),
                     xfr_version, cols, rows, n_bytes);
}

}  // namespace transferase
