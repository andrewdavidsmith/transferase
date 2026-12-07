// SPDX-License-Identifier: MIT; Copyright 2026 Andrew D Smith

#ifndef LIB_HTTP_ERROR_CODE_HPP_
#define LIB_HTTP_ERROR_CODE_HPP_

#include <cstdint>
#include <string>
#include <system_error>
#include <utility>

/// @brief Enum for error codes related to http
enum class http_error_code : std::uint8_t {
  ok = 0,
  connect_failed = 1,
  handshake_failed = 2,
  send_request_failed = 3,
  receive_header_failed = 4,
  unknown_content_length = 5,
  reading_content_failed = 6,
  inactive_timeout = 7,
};

template <>
struct std::is_error_code_enum<http_error_code> : public std::true_type {};

struct http_error_category : std::error_category {
  // clang-format off
  auto name() const noexcept -> const char * override {return "http";}
  auto message(int code) const -> std::string override {
    using std::string_literals::operator""s;
    switch (code) {
    case 0: return "ok"s;
    case 1: return "connect failed"s;
    case 2: return "handshake failed"s;
    case 3: return "send request failed"s;
    case 4: return "receive header failed"s;
    case 5: return "unknown content length"s;
    case 6: return "reading content failed"s;
    case 7: return "inactive timeout"s;
    default: return "unknown error"s;
    }
    std::unreachable();
  }
  // clang-format on
};

inline auto
make_error_code(http_error_code e) -> std::error_code {
  static auto category = http_error_category{};
  return std::error_code(std::to_underlying(e), category);
}

#endif  // LIB_HTTP_ERROR_CODE_HPP_
