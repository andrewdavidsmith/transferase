// SPDX-License-Identifier: MIT; Copyright 2026 Andrew D Smith

#include "genomic_interval.hpp"
#include "genomic_interval_impl.hpp"

#include "genome_index.hpp"
#include "genome_index_metadata.hpp"

#include <algorithm>
#include <cerrno>
#include <charconv>
#include <fstream>
#include <iterator>
#include <ranges>
#include <span>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace transferase {

[[nodiscard]] STATIC auto
parse(const genome_index_metadata &meta, const std::string_view line,
      std::error_code &ec) noexcept -> genomic_interval {
  const auto is_delim = [](const auto x) { return x == '\t' || x == ' '; };

  const auto line_end = std::cend(line);

  // Parse chromosome name
  auto cursor = std::ranges::find_if(line, is_delim);
  if (cursor == line_end)
    ec = genomic_interval_error_code::error_parsing_bed_line;
  const std::string chrom_name(std::cbegin(line), cursor);
  // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic)
  cursor += (cursor != line_end);  // skip delim if not at end

  // Parse start
  std::uint32_t start{};
  if (!ec) {
    const auto [itr, parse_err] = std::from_chars(cursor, line_end, start);
    if (!ec && parse_err != std::errc{})
      ec = genomic_interval_error_code::error_parsing_bed_line;
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic)
    cursor = itr + (itr != line_end);  // and skip delim if not at end
  }

  // Parse stop
  std::uint32_t stop{};
  {
    const auto [itr, parse_err] = std::from_chars(cursor, line_end, stop);
    if (!ec && parse_err != std::errc{})
      ec = genomic_interval_error_code::error_parsing_bed_line;
  }

  // Find chromosome ID
  const auto ch_id_itr = meta.chrom_index.find(chrom_name);
  if (!ec && ch_id_itr == std::cend(meta.chrom_index))
    ec = genomic_interval_error_code::chrom_name_not_found_in_index;

  // Check interval
  if (!ec && stop > meta.chrom_size[ch_id_itr->second])
    ec = genomic_interval_error_code::interval_past_chrom_end_in_index;

  return ec ? genomic_interval{}
            : genomic_interval{
                .ch_id = ch_id_itr->second,
                .start = start,
                .stop = stop,
              };
}

[[nodiscard]] auto
genomic_interval::read(const genome_index &index, const std::string &filename,
                       std::error_code &ec) noexcept
  -> std::vector<genomic_interval> {
  const genome_index_metadata &meta = index.meta;
  ec = std::error_code{};
  std::ifstream in{filename};
  if (!in) {
    ec = std::make_error_code(std::errc(errno));
    return {};
  }

  std::vector<genomic_interval> v;
  std::string line;
  while (getline(in, line)) {
    const auto gi = parse(meta, line, ec);
    if (ec)
      return {};
    v.push_back(gi);
  }
  return v;
}

[[nodiscard]] auto
genomic_interval::are_sorted(
  const std::vector<genomic_interval> &intervals) noexcept -> bool {
  static constexpr auto initial_n_chroms = 64;
  // check that chroms appear consecutively
  std::vector<std::uint32_t> chroms_seen(initial_n_chroms, 0);
  std::int32_t prev_ch_id{genomic_interval::not_a_chrom};
  for (const auto &i : intervals) {
    // ADS: double the size of we need more space
    if (std::cmp_less(std::ssize(chroms_seen), i.ch_id))
      chroms_seen.resize(2 * std::size(chroms_seen));
    chroms_seen[i.ch_id] += (i.ch_id != prev_ch_id);
    prev_ch_id = i.ch_id;
  }
  if (std::ranges::any_of(chroms_seen, [](const auto x) { return x > 1; }))
    return false;

  const auto same_chrom = [](const auto a, const auto b) {
    return a.ch_id == b.ch_id;
  };

  bool is_sorted = true;
  for (const auto &intervals_for_chrom :
       intervals | std::views::chunk_by(same_chrom)) {
    for (std::uint32_t prev_start{0}; const auto g : intervals_for_chrom) {
      is_sorted = is_sorted && (prev_start <= g.start);
      prev_start = g.start;
    }
  }
  return is_sorted;
}

}  // namespace transferase
