// SPDX-License-Identifier: MIT; Copyright 2026 Andrew D Smith

#include <command_query.hpp>

#include "unit_test_utils_cli.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cstdlib>  // for EXIT_SUCCESS
#include <cstring>
#include <filesystem>
#include <iterator>  // for std::size
#include <string>
#include <system_error>

TEST(command_query_test, intervals_basic_local_test) {
  // Input files for test
  static constexpr auto index_directory = "data";
  static constexpr auto genome_name = "pAntiquusx";
  static constexpr auto methylome_directory = "data";
  static constexpr auto methylome_name = "SRX012346";
  static constexpr auto intervals_file = "data/pAntiquusx_promoters.bed";
  // Output filename and expected output
  static constexpr auto expected_output_file =
    "data/pAntiquusx_promoters_local.txt";
  const auto output_file =
    generate_temp_filename_cli("intervals_basic_local_test.txt");
  static const auto argv = std::array{
    // clang-format off
    "query",
    "--local",
    "-x",
    index_directory,
    "-g",
    genome_name,
    "-d",
    methylome_directory,
    "-m",
    methylome_name,
    "-i",
    intervals_file,
    "-o",
    std::data(output_file),
    "--bed",
    // clang-format on
  };
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-const-cast)
  const auto argv_no_const = const_cast<char **>(std::data(argv));
  const auto args = std::span(argv_no_const, std::size(argv));

  const int result = command_query_main(args);

  // Check that the output file is created
  EXPECT_EQ(result, EXIT_SUCCESS);
  std::error_code error;
  EXPECT_TRUE(std::filesystem::exists(output_file, error));

  const bool output_files_identical =
    files_are_identical_cli(output_file, expected_output_file);
  EXPECT_TRUE(output_files_identical);

  // Clean up: delete test files only if tests pass
  if (output_files_identical) {
    remove_file_cli(output_file, error);
    EXPECT_FALSE(error);
  }
}

TEST(command_query_test, intervals_basic_local_test_scores) {
  // Input files for test
  static constexpr auto index_directory = "data";
  static constexpr auto genome_name = "pAntiquusx";
  static constexpr auto methylome_directory = "data";
  static constexpr auto methylome_name = "SRX012346";
  static constexpr auto intervals_file = "data/pAntiquusx_promoters.bed";
  // Output filename and expected output
  static constexpr auto output_file = "data/output_file.txt";
  static constexpr auto unexpected_output_file =
    "data/pAntiquusx_promoters_local.txt";
  static constexpr auto argv = std::array{
    // clang-format off
    "query",
    "--local",
    "-x",
    index_directory,
    "--genome",
    genome_name,
    "-d",
    methylome_directory,
    "-m",
    methylome_name,
    "-i",
    intervals_file,
    "-o",
    output_file,
    "--scores",
    // clang-format on
  };
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-const-cast)
  const auto argv_no_const = const_cast<char **>(std::data(argv));
  const auto args = std::span(argv_no_const, std::size(argv));

  const int result = command_query_main(args);

  // Check that the output file is created
  EXPECT_EQ(result, EXIT_SUCCESS);
  std::error_code error;
  EXPECT_TRUE(std::filesystem::exists(output_file, error));
  const bool output_files_identical =
    files_are_identical_cli(output_file, unexpected_output_file);
  EXPECT_FALSE(output_files_identical);

  // Clean up: delete test files only if tests pass
  if (!output_files_identical) {
    remove_file_cli(output_file, error);
    EXPECT_FALSE(error);
  }
}

TEST(command_query_test, intervals_failing_remote_test) {
  // Input files for test
  static constexpr auto genome_name = "pAntiquusx";
  static constexpr auto index_file = "data/pAntiquusx.cpg_idx";
  static constexpr auto methylome_name = "SRX012346";
  static constexpr auto intervals_file = "data/pAntiquusx_promoters.bed";
  static constexpr auto bad_port = "123";
  // Output filename and expected output
  static constexpr auto output_file = "data/remote_output_file.txt";

  // Define command line arguments
  static constexpr auto argv = std::array{
    // clang-format off
    "query",
    "-s",
    "localhost",
    "-p",
    bad_port,
    "-g",
    genome_name,
    "-x",
    index_file,
    "-i",
    intervals_file,
    "-m",
    methylome_name,
    "-o",
    output_file,
    // clang-format on
  };
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-const-cast)
  const auto argv_no_const = const_cast<char **>(std::data(argv));
  const auto args = std::span(argv_no_const, std::size(argv));

  const int result = command_query_main(args);

  // Check that the output file is created
  EXPECT_NE(result, EXIT_SUCCESS);
  EXPECT_FALSE(std::filesystem::exists(output_file));

  // Clean up: delete test files
  if (std::filesystem::exists(output_file)) {
    const auto remove_ok = std::filesystem::remove(output_file);
    EXPECT_TRUE(remove_ok);
  }
}

TEST(command_query_test, bins_basic_local_test) {
  // Input files for test
  static constexpr auto index_directory = "data";
  static constexpr auto genome_name = "pAntiquusx";
  static constexpr auto methylome_directory = "data";
  static constexpr auto methylome_name = "SRX012346";
  // Output filename and expected output
  static constexpr auto output_file = "data/output_file.txt";
  static constexpr auto expected_output_file =
    "data/SRX012346_bin100_local.txt";
  static constexpr auto argv = std::array{
    // clang-format off
    "query",
    "--local",
    "-x",
    index_directory,
    "-g",
    genome_name,
    "-d",
    methylome_directory,
    "-m",
    methylome_name,
    "-o",
    output_file,
    "-b",
    "100",
    "--bed",
    // clang-format on
  };
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-const-cast)
  const auto argv_no_const = const_cast<char **>(std::data(argv));
  const auto args = std::span(argv_no_const, std::size(argv));

  const int result = command_query_main(args);

  // Check that the output file is created
  EXPECT_EQ(result, EXIT_SUCCESS);
  std::error_code error;
  EXPECT_TRUE(std::filesystem::exists(output_file, error));

  const bool output_files_identical =
    files_are_identical_cli(output_file, expected_output_file);
  EXPECT_TRUE(output_files_identical);

  // Clean up: delete test files only if tests pass
  if (output_files_identical) {
    remove_file_cli(output_file, error);
    EXPECT_FALSE(error);
  }
}
