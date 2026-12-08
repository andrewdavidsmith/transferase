// SPDX-License-Identifier: MIT; Copyright 2026 Andrew D Smith

#include <command_check.hpp>

#include <gtest/gtest.h>

#include <array>    // for array
#include <cstdlib>  // for EXIT_SUCCESS
#include <string>
#include <string_view>  // for operator""sv

TEST(command_check_test, basic_test) {
  static constexpr auto methylome_directory = "data/lutions/methylomes";
  static constexpr auto index_directory = "data/lutions/indexes";
  static constexpr auto genome_name = "eJolteon";
  using std::literals::string_view_literals::operator""sv;
  static constexpr auto methylome_names = std::array{
    "eJolteon_brain"sv,
    "eJolteon_tail"sv,
    "eJolteon_ear"sv,
  };

  // Define command line arguments
  const auto argv = std::array{
    // clang-format off
    "check",
    "-v",
    "error",
    "-x",
    index_directory,
    "-g",
    genome_name,
    "-d",
    methylome_directory,
    "-m",
    std::data(methylome_names[0]),
    std::data(methylome_names[1]),
    std::data(methylome_names[2]),
    // clang-format on
  };
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-const-cast)
  const auto argv_no_const = const_cast<char **>(std::data(argv));
  const auto args = std::span(argv_no_const, std::size(argv));

  // Run the main function
  const int result = command_check_main(args);
  EXPECT_EQ(result, EXIT_SUCCESS);
}
