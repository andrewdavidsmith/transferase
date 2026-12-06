// SPDX-License-Identifier: MIT; Copyright 2026 Andrew D Smith

#ifndef LIB_GENOMIC_INTERVAL_IMPL_HPP_
#define LIB_GENOMIC_INTERVAL_IMPL_HPP_

#ifdef UNIT_TEST
#define STATIC
#else
#define STATIC static
#endif

#include <string_view>
#include <system_error>

namespace transferase {

struct genomic_interval;
struct genome_index_metadata;

[[nodiscard]] STATIC auto
parse(const genome_index_metadata &meta, const std::string_view line,
      std::error_code &ec) noexcept -> genomic_interval;

}  // namespace transferase

#endif  // LIB_GENOMIC_INTERVAL_IMPL_HPP_
