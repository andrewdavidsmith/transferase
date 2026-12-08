// SPDX-License-Identifier: MIT; Copyright 2026 Andrew D Smith

#include <command_merge.hpp>

#include "unit_test_utils_cli.hpp"

#include <methylome_data.hpp>
#include <methylome_metadata.hpp>

#include <gtest/gtest.h>

#include <array>
#include <cstdlib>  // for EXIT_SUCCESS
#include <filesystem>
#include <string>
#include <string_view>
#include <system_error>

using namespace transferase;  // NOLINT

TEST(command_merge_test, basic_local_test) {
  // Input files for test
  static constexpr auto methylome_directory = "data/lutions/methylomes";
  using std::literals::string_view_literals::operator""sv;
  static constexpr auto methylome_names = std::array{
    "eFlareon_brain"sv,
    "eFlareon_tail"sv,
    "eFlareon_ear"sv,
  };
  // Output filename and expected output
  static constexpr auto output_directory = "data/lutions";
  static constexpr auto merged_name = "eFlareon_merged";
  // ADS: bad idea to fully specify the name of this file with suffix
  static constexpr auto expected_output_data_file =
    "data/lutions/eFlareon_merged_expected.m16";

  // Define command line arguments
  static constexpr auto argv = std::array{
    // clang-format off
    "merge",
    "-o",
    output_directory,
    "-d",
    methylome_directory,
    "-m",
    std::data(methylome_names[0]),
    std::data(methylome_names[1]),
    std::data(methylome_names[2]),
    "-n",
    merged_name,
    "-v",
    "debug",
    // clang-format on
  };
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-const-cast)
  const auto argv_no_const = const_cast<char **>(std::data(argv));
  const auto args = std::span(argv_no_const, std::size(argv));

  const int result = command_merge_main(args);
  EXPECT_EQ(result, EXIT_SUCCESS);

  std::error_code ec;

  const auto output_meta_fn =
    methylome_metadata::compose_filename(output_directory, merged_name);
  const auto meta_exists = std::filesystem::exists(output_meta_fn, ec);
  EXPECT_FALSE(ec);
  EXPECT_TRUE(meta_exists);

  const auto output_data_fn =
    methylome_data::compose_filename(output_directory, merged_name);
  const auto data_exists = std::filesystem::exists(output_data_fn, ec);
  EXPECT_FALSE(ec);
  EXPECT_TRUE(data_exists);
  EXPECT_TRUE(
    files_are_identical_cli(output_data_fn, expected_output_data_file));
  if (meta_exists && data_exists) {
    auto remove_ok = std::filesystem::remove(output_data_fn, ec);
    EXPECT_TRUE(remove_ok);
    remove_ok = std::filesystem::remove(output_meta_fn, ec);
    EXPECT_TRUE(remove_ok);
  }
  EXPECT_FALSE(ec);
}
