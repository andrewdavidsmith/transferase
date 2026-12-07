// SPDX-License-Identifier: MIT; Copyright 2026 Andrew D Smith

#ifndef LIB_GENOME_INDEX_IMPL_HPP_
#define LIB_GENOME_INDEX_IMPL_HPP_

#ifdef UNIT_TEST
#define STATIC
#else
#define STATIC static
#endif

#include "genome_index_data.hpp"

#include <cstddef>  // std::size_t
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace transferase {

struct genome_file {
  std::error_code ec{};
  char *data{};
  std::size_t sz{};
};

[[nodiscard]] STATIC auto
mmap_genome(const std::string &filename) noexcept -> genome_file;

[[nodiscard]] STATIC auto
cleanup_mmap_genome(const genome_file &gf) noexcept -> std::error_code;

[[nodiscard]] STATIC auto
get_cpgs(const std::string_view chrom) noexcept -> genome_index_data::vec;

[[nodiscard]] STATIC auto
get_chrom_name_starts(const std::span<const char> data) noexcept
  -> std::vector<std::ptrdiff_t>;

[[nodiscard]] STATIC auto
get_chrom_name_stops(std::vector<std::ptrdiff_t> starts,
                     const std::span<const char> data) noexcept
  -> std::vector<std::ptrdiff_t>;

[[nodiscard]] STATIC auto
get_chroms(const std::span<const char> data,
           const std::vector<std::ptrdiff_t> &name_starts,
           const std::vector<std::ptrdiff_t> &name_stops) noexcept
  -> std::vector<std::string_view>;

}  // namespace transferase

#endif  // LIB_GENOME_INDEX_IMPL_HPP_
