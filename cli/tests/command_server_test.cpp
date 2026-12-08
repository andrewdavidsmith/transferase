// SPDX-License-Identifier: MIT; Copyright 2026 Andrew D Smith

#include <command_server.hpp>

#include <gtest/gtest.h>

#include <array>
#include <cstdlib>  // for EXIT_FAILURE
#include <string>

TEST(command_server_test, failing_server_missing_directory) {
  static constexpr auto methylome_directory = "data/lutions/methylomes";
  static constexpr auto index_directory = "data/lutions/indexes_non_existant";
  static constexpr auto argv = std::array{
    // clang-format off
    "server",
    "-v",
    "error",
    "-s",
    "localhost",
    "-x",
    index_directory,
    "-m",
    methylome_directory,
    // clang-format on
  };
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-const-cast)
  const auto argv_no_const = const_cast<char **>(std::data(argv));
  const auto args = std::span(argv_no_const, std::size(argv));

  const int res = command_server_main(args);
  EXPECT_NE(res, EXIT_SUCCESS);
}
