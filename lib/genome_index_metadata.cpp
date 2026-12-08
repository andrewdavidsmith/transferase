// SPDX-License-Identifier: MIT; Copyright 2026 Andrew D Smith

#include "genome_index_metadata.hpp"

#include "environment_utilities.hpp"
#include "nlohmann/json.hpp"

#include <algorithm>
#include <cerrno>
#include <cstdint>  // for std::uint32_t
#include <filesystem>
#include <fstream>
#include <functional>  // for std::plus
#include <iterator>    // for std::cbegin
#include <numeric>     // for std::adjacent_difference
#include <string>
#include <system_error>
#include <tuple>  // for std::tie, std::tuple
#include <vector>

namespace transferase {

[[nodiscard]] auto
genome_index_metadata::init_env() noexcept -> std::error_code {
  version = get_version();
  creation_time = get_time_as_string();
  std::error_code ec;
  std::tie(host, ec) = get_hostname();
  if (ec)
    return ec;
  std::tie(user, ec) = get_username();
  return ec;
}

[[nodiscard]] auto
genome_index_metadata::get_n_bins(const std::uint32_t bin_size) const noexcept
  -> std::uint32_t {
  const auto get_n_bins_for_chrom = [&](const auto chrom_size) {
    return (chrom_size + bin_size - 1) / bin_size;
  };
  return std::transform_reduce(std::cbegin(chrom_size), std::cend(chrom_size),
                               static_cast<std::uint32_t>(0), std::plus{},
                               get_n_bins_for_chrom);
}

[[nodiscard]] auto
genome_index_metadata::get_n_windows(
  const std::uint32_t window_step) const noexcept -> std::uint32_t {
  return get_n_bins(window_step);
}

[[nodiscard]] auto
genome_index_metadata::tostring() const noexcept -> std::string {
  static constexpr auto n_indent = 4;
  const nlohmann::json data = *this;
  return data.dump(n_indent);
}

[[nodiscard]] auto
genome_index_metadata::get_n_cpgs_chrom() const noexcept
  -> std::vector<std::uint32_t> {
  std::vector<std::uint32_t> n_cpgs_chrom(chrom_offset);
  n_cpgs_chrom.push_back(n_cpgs);
  std::adjacent_difference(std::cbegin(n_cpgs_chrom), std::cend(n_cpgs_chrom),
                           std::begin(n_cpgs_chrom));
#if __cpp_lib_shift >= 202202L
  std::ranges::shift_left(n_cpgs_chrom, 1);
#else
  // NOLINTNEXTLINE(modernize-use-ranges)
  std::shift_left(std::begin(n_cpgs_chrom), std::end(n_cpgs_chrom), 1);
#endif
  n_cpgs_chrom.resize(std::size(n_cpgs_chrom) - 1);
  return n_cpgs_chrom;
}

[[nodiscard]] auto
genome_index_metadata::read(const std::string &json_filename,
                            std::error_code &ec) noexcept
  -> genome_index_metadata {
  std::ifstream in(json_filename);
  if (!in) {
    ec = std::make_error_code(std::errc(errno));
    return {};
  }
  const nlohmann::json data = nlohmann::json::parse(in, nullptr, false);
  if (data.is_discarded()) {
    ec = std::make_error_code(std::errc::invalid_argument);
    return {};
  }
  genome_index_metadata meta = data;
  return meta;
}

[[nodiscard]]
static inline auto
make_genome_index_metadata_filename(const std::string &dirname,
                                    const std::string &genome_name) {
  const auto with_extension =
    std::format("{}{}", genome_name, genome_index_metadata::filename_extension);
  return (std::filesystem::path{dirname} / with_extension).string();
}

[[nodiscard]] auto
genome_index_metadata::read(const std::string &dirname,
                            const std::string &genome_name,
                            std::error_code &ec) noexcept
  -> genome_index_metadata {
  return read(make_genome_index_metadata_filename(dirname, genome_name), ec);
}

[[nodiscard]] auto
genome_index_metadata::write(const std::string &json_filename) const noexcept
  -> std::error_code {
  std::ofstream out(json_filename);
  if (!out)
    return std::make_error_code(std::errc(errno));
  if (!(out << tostring()))
    return std::make_error_code(std::errc(errno));
  return {};
}

}  // namespace transferase
