// SPDX-License-Identifier: MIT; Copyright 2026 Andrew D Smith

#include <command_server.hpp>

#include <gtest/gtest.h>

#include <array>
#include <cstdlib>  // for EXIT_FAILURE
#include <string>

TEST(command_server_test, failing_server_missing_directory) {
  static constexpr auto methylome_directory = "data/lutions/methylomes";
  static constexpr auto index_directory = "data/lutions/indexes_non_existant";
  // Define command line arguments
  const auto argv = std::array{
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
  const int argc = static_cast<int>(std::size(argv));
  // NOLINTNEXTLINE(*-const-cast)
  const int res =
    command_server_main(argc, const_cast<char **>(std::data(argv)));
  EXPECT_NE(res, EXIT_SUCCESS);
}
