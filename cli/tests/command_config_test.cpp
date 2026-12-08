// SPDX-License-Identifier: MIT; Copyright 2026 Andrew D Smith

#include <command_config.hpp>

#include "unit_test_utils_cli.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cstdlib>  // for EXIT_FAILURE, EXIT_SUCCESS
#include <filesystem>
#include <iterator>  // for std::size
#include <string>

TEST(command_config_test, run_success) {
  static constexpr auto config_dir = "a_config_dir";
  static constexpr auto argv = std::array{
    // clang-format off
    "config",
    "-c",
    config_dir,
    "--debug",
    "-s",
    "example.com",
    "-p",
    "5000",
    "--download",
    "none",
    // clang-format on
  };
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-const-cast)
  const auto argv_no_const = const_cast<char **>(std::data(argv));
  const auto args = std::span(argv_no_const, std::size(argv));

  EXPECT_EQ(argv[0], "config");
  const int ret = command_config_main(args);
  EXPECT_EQ(ret, EXIT_SUCCESS);

  std::error_code error;
  remove_directories_cli(config_dir, error);
  EXPECT_FALSE(error);
}
