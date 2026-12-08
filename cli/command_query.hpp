// SPDX-License-Identifier: MIT; Copyright 2026 Andrew D Smith

#ifndef CLI_COMMAND_QUERY_HPP_
#define CLI_COMMAND_QUERY_HPP_

#include <span>

auto
command_query_main(const std::span<char *> args) -> int;

#endif  // CLI_COMMAND_QUERY_HPP_
