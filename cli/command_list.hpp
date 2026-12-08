// SPDX-License-Identifier: MIT; Copyright 2026 Andrew D Smith

#ifndef CLI_COMMAND_LIST_HPP_
#define CLI_COMMAND_LIST_HPP_

#include <span>

auto
command_list_main(const std::span<char *> args) -> int;

#endif  // CLI_COMMAND_LIST_HPP_
