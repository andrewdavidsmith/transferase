// SPDX-License-Identifier: MIT; Copyright 2026 Andrew D Smith

#ifndef LIB_TRANSFER_STATS_HPP_
#define LIB_TRANSFER_STATS_HPP_

#include <algorithm>
#include <cstdint>
#include <format>
#include <limits>
#include <string>

struct transfer_stats {
  std::uint32_t n_xfrs{};
  std::uint32_t xfr_bytes{};
  std::uint32_t min_xfr_size{std::numeric_limits<std::uint32_t>::max()};
  std::uint32_t max_xfr_size{};

  auto
  update(const std::uint32_t n_bytes) -> void {
    // Don't count zero-byte reads
    if (n_bytes == 0)
      return;
    ++n_xfrs;
    const auto delta_bytes = n_bytes - xfr_bytes;
    xfr_bytes = n_bytes;
    max_xfr_size = std::max(max_xfr_size, delta_bytes);
    min_xfr_size = std::min(min_xfr_size, delta_bytes);
  }

  [[nodiscard]] auto
  str() const -> std::string {
    static constexpr auto fmt = "{}B, N={}, max={}B, min={}B";
    return std::format(fmt, xfr_bytes, n_xfrs, max_xfr_size, min_xfr_size);
  }
};

#endif  // LIB_TRANSFER_STATS_HPP_
