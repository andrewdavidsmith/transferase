// SPDX-License-Identifier: MIT; Copyright 2026 Andrew D Smith

#include "genome_index.hpp"

#include "genome_index_impl.hpp"
#include "genomic_interval.hpp"

#include <gtest/gtest.h>

#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

using namespace transferase;  // NOLINT

TEST(genome_index_test, filename_functions) {
  static constexpr auto filename1 = "asdf";

  std::error_code ec;
  auto assembly = genome_index::parse_genome_name(filename1, ec);
  EXPECT_EQ(ec, std::errc::invalid_argument);
  EXPECT_EQ(assembly, std::string{});

  static constexpr auto valid_ref_genome = "asdf.faa.gz";
  assembly = genome_index::parse_genome_name(valid_ref_genome, ec);
  EXPECT_FALSE(ec);
  EXPECT_EQ(assembly, "asdf");
}

TEST(genome_index_test, mmap_genome_non_existent_file) {
  auto gf = mmap_genome("non_existent_file.txt");
  EXPECT_TRUE(gf.ec);
  EXPECT_EQ(gf.data, nullptr);
  EXPECT_EQ(gf.sz, 0U);
}

TEST(genome_index_test, mmap_genome_valid_file) {
  static constexpr auto filename = "data/tProrsus1.fa";
  auto gf = mmap_genome(filename);
  EXPECT_FALSE(gf.ec);
  EXPECT_NE(gf.data, nullptr);
  EXPECT_GT(gf.sz, 0U);
  [[maybe_unused]] const auto unused = cleanup_mmap_genome(gf);

  // Create a temporary file with some content
  std::ofstream outfile("test_genome.txt");
  outfile << ">chr1\nACGT\n>chr2\nGGCC\n";
  outfile.close();

  gf = mmap_genome("test_genome.txt");
  EXPECT_FALSE(gf.ec);
  EXPECT_NE(gf.data, nullptr);
  EXPECT_GT(gf.sz, 0U);

  [[maybe_unused]] const auto err = cleanup_mmap_genome(gf);
  const bool remove_ok = std::filesystem::remove("test_genome.txt");
  EXPECT_TRUE(remove_ok);
}

TEST(genome_index_test, mmap_genome_invalid_file) {
  static constexpr auto invalid_filename = "/not_a_file";
  auto gf = mmap_genome(invalid_filename);
  EXPECT_TRUE(gf.ec);
  EXPECT_EQ(gf.data, nullptr);
  EXPECT_EQ(gf.sz, 0U);
}

TEST(genome_index_test, cleanup_mmap_genome_valid_unmap) {
  static constexpr auto filename = "data/tProrsus1.fa";
  auto gf = mmap_genome(filename);
  ASSERT_FALSE(gf.ec);
  ASSERT_NE(gf.data, nullptr);
  ASSERT_GT(gf.sz, 0U);
  const auto err = cleanup_mmap_genome(gf);
  EXPECT_FALSE(err);
}

TEST(genome_index_test, cleanup_mmap_genome_valid_data) {
  // Create a temporary file with some content
  std::ofstream outfile("test_genome.txt");
  outfile << ">chr1\nACGT\n>chr2\nGGCC\n";
  outfile.close();

  auto gf = mmap_genome("test_genome.txt");
  EXPECT_FALSE(gf.ec);

  const auto err = cleanup_mmap_genome(gf);
  EXPECT_FALSE(err);
  const bool remove_ok = std::filesystem::remove("test_genome.txt");
  EXPECT_TRUE(remove_ok);
}

TEST(genome_index_test, cleanup_mmap_genome_invalid_unmap) {
  genome_file gf = {std::error_code{}, nullptr, 0};
  auto err = cleanup_mmap_genome(gf);
  EXPECT_TRUE(err);
}

TEST(get_cpgs_test, valid_chromosome) {
  const std::string_view chrom = "ACGTGCGTGCGT";
  const auto cpgs = get_cpgs(chrom);
  using T = decltype(cpgs);
  const T expected = {1, 5, 9};
  EXPECT_EQ(cpgs, expected);
}

TEST(get_cpgs_test, no_cpgs) {
  const std::string_view chrom = "AACCTTGG";
  auto cpgs = get_cpgs(chrom);
  EXPECT_TRUE(cpgs.empty());
}

TEST(genome_index_test, get_chrom_name_starts_valid_data) {
  {
    constexpr auto data = ">chrom1\nATCG\n>chrom2\nGCTA";
    const auto data_sp = std::span<const char>(data, std::strlen(data));
    const auto starts = get_chrom_name_starts(data_sp);
    const auto expected = std::vector<std::ptrdiff_t>{0, 13};
    EXPECT_EQ(starts, expected);
  }
  {
    constexpr auto data = ">chr1\nACGT\n>chr2\nGGCC\n";
    const auto data_sp = std::span<const char>(data, std::strlen(data));
    const auto starts = get_chrom_name_starts(data_sp);
    EXPECT_EQ(starts.size(), 2U);
    EXPECT_EQ(starts[0], 0U);
    EXPECT_EQ(starts[1], 11U);
  }
}

TEST(genome_index_test, get_chrom_name_stops_valid_data) {
  {
    constexpr auto data = ">chrom1\nATCG\n>chrom2\nGCTA";
    const auto data_sp = std::span<const char>(data, std::strlen(data));
    const auto starts = get_chrom_name_starts(data_sp);
    const auto stops = get_chrom_name_stops(starts, data_sp);
    const auto expected = std::vector<std::ptrdiff_t>{7, 20};
    EXPECT_EQ(stops, expected);
  }
  {
    constexpr auto data = ">chr1\nACGT\n>chr2\nGGCC\n";
    const auto data_sp = std::span<const char>(data, std::strlen(data));
    const auto starts = get_chrom_name_starts(data_sp);
    const auto stops = get_chrom_name_stops(starts, data_sp);
    EXPECT_EQ(std::size(stops), 2U);
    EXPECT_EQ(stops[0], 5U);
    EXPECT_EQ(stops[1], 16U);
  }
}

TEST(genome_index_test, get_chroms_valid_data) {
  {
    const auto data = ">chrom1\nATCG\n>chrom2\nGCTA";
    const auto data_sp = std::span<const char>(data, std::strlen(data));
    const auto starts = get_chrom_name_starts(data_sp);
    const auto stops = get_chrom_name_stops(starts, data_sp);
    const auto chroms = get_chroms(data_sp, starts, stops);
    // ADS: notice the inclusion of the newline for one chrom
    const auto expected = std::vector<std::string_view>{"ATCG\n", "GCTA"};
    EXPECT_EQ(chroms, expected);
  }
  {
    const auto data = ">chr1\nACGT\n>chr2\nGGCC\n";
    const auto data_sp = std::span<const char>(data, std::strlen(data));
    const auto starts = get_chrom_name_starts(data_sp);
    const auto stops = get_chrom_name_stops(starts, data_sp);
    const auto chroms = get_chroms(data_sp, starts, stops);
    EXPECT_EQ(chroms.size(), 2U);
    EXPECT_EQ(chroms[0], "ACGT\n");
    EXPECT_EQ(chroms[1], "GGCC\n");
  }
}

TEST(genome_index_test, make_genome_index_valid_genome_file) {
  std::error_code ec;
  const auto index = genome_index::make_genome_index("data/tProrsus1.fa", ec);
  EXPECT_FALSE(ec);
  EXPECT_GT(std::size(index.meta.chrom_order), 0U);
  EXPECT_GT(std::size(index.meta.chrom_size), 0U);
  EXPECT_GT(std::size(index.data.positions), 0U);
}

TEST(genome_index_test, initialize_genome_index_invalid_genome_file) {
  std::error_code ec;
  const auto index = genome_index::make_genome_index("data/intervals.bed", ec);
  EXPECT_TRUE(ec);
  EXPECT_EQ(std::size(index.meta.chrom_order), 0U);
  EXPECT_EQ(std::size(index.meta.chrom_size), 0U);
  EXPECT_EQ(std::size(index.data.positions), 0U);
}

TEST(genome_index_test, get_n_cpgs_per_interval_small) {
  static const auto expected_n_cpgs = std::vector{2U, 2U, 2U};
  std::error_code ec;
  const auto index = genome_index::read("data", "pAntiquusx", ec);
  EXPECT_FALSE(ec);
  const auto intervals =
    genomic_interval::read(index, "data/pAntiquusx_promoters.bed", ec);
  EXPECT_FALSE(ec);
  const auto n_cpgs = index.get_n_cpgs(intervals);
  EXPECT_EQ(std::size(n_cpgs), std::size(intervals));
  EXPECT_EQ(n_cpgs, expected_n_cpgs) << index.tostring();
}

TEST(genome_index_test, get_n_cpgs_per_interval) {
  std::error_code ec;
  const auto index = genome_index::read("data", "tProrsus1", ec);
  EXPECT_FALSE(ec);
  const auto intervals =
    genomic_interval::read(index, "data/tProrsus1_intervals.bed", ec);
  EXPECT_FALSE(ec);
  const auto n_cpgs = index.get_n_cpgs(intervals);
  EXPECT_EQ(std::size(n_cpgs), std::size(intervals));
  EXPECT_EQ(n_cpgs.front(), 20U);
  EXPECT_EQ(n_cpgs.back(), 22U);
}

TEST(genome_index_test, get_n_cpgs_per_bin_small) {
  static const auto expected_n_cpgs =
    std::vector{0U, 1U, 0U, 1U, 1U, 0U, 1U, 0U, 1U, 0U, 1U};
  static constexpr auto bin_size = 6U;
  std::error_code ec;
  const auto index = genome_index::read("data", "pAntiquusx", ec);
  EXPECT_FALSE(ec);
  const auto n_cpgs = index.get_n_cpgs(bin_size);
  EXPECT_EQ(std::size(n_cpgs), 11U);
  EXPECT_EQ(n_cpgs, expected_n_cpgs);
}

TEST(genome_index_test, get_n_cpgs_per_bin) {
  std::error_code ec;
  const auto index = genome_index::read("data", "tProrsus1", ec);
  EXPECT_FALSE(ec);
  const auto bin_size = 200U;
  const auto n_cpgs = index.get_n_cpgs(bin_size);
  EXPECT_EQ(std::size(n_cpgs), 490U);
  EXPECT_EQ(n_cpgs.front(), 10U);
  EXPECT_EQ(n_cpgs.back(), 12U);
}
