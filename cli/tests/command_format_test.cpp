// SPDX-License-Identifier: MIT; Copyright 2026 Andrew D Smith

#include <command_format.hpp>

#include "unit_test_utils_cli.hpp"

#include <methylome_data.hpp>
#include <methylome_metadata.hpp>

#include <gtest/gtest.h>

#include <cstdlib>
#include <filesystem>
#include <string>
#include <system_error>

using namespace transferase;  // NOLINT

TEST(command_format_test, basic_test) {
  // Input files for test
  static constexpr auto methylome_directory = "data/lutions/methylomes";
  static constexpr auto index_directory = "data/lutions/indexes";
  static constexpr auto output_directory = "data/lutions";
  static constexpr auto genome_name = "eFlareon";
  static constexpr auto methylome_name = "eFlareon_brain";
  static constexpr auto methylation_file =
    "data/lutions/raw/eFlareon_brain.sym.gz";
  static constexpr auto argv = {
    // clang-format off
    "format",
    "-x",
    index_directory,
    "-g",
    genome_name,
    "-d",
    output_directory,
    "-m",
    methylation_file,
    // clang-format on
  };
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-const-cast)
  const auto argv_no_const = const_cast<char **>(std::data(argv));
  const auto args = std::span(argv_no_const, std::size(argv));

  const int result = command_format_main(args);
  EXPECT_EQ(result, EXIT_SUCCESS);

  const auto data_outfile =
    methylome_data::compose_filename(output_directory, methylome_name);
  std::error_code ec;
  const auto data_outfile_exists = std::filesystem::exists(data_outfile, ec);
  EXPECT_EQ(ec, std::error_code{});
  EXPECT_TRUE(data_outfile_exists);

  const auto expected_data_outfile =
    methylome_data::compose_filename(methylome_directory, methylome_name);
  EXPECT_TRUE(files_are_identical_cli(data_outfile, expected_data_outfile));

  if (std::filesystem::exists(data_outfile, ec)) {
    const auto remove_ok = std::filesystem::remove(data_outfile, ec);
    EXPECT_TRUE(remove_ok);
  }
  EXPECT_EQ(ec, std::error_code{});

  const auto meta_outfile =
    methylome_metadata::compose_filename(output_directory, methylome_name);
  if (std::filesystem::exists(meta_outfile, ec)) {
    const auto remove_ok = std::filesystem::remove(meta_outfile, ec);
    EXPECT_TRUE(remove_ok);
  }
  EXPECT_EQ(ec, std::error_code{});
}
