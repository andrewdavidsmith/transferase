// SPDX-License-Identifier: MIT; Copyright 2026 Andrew D Smith

#include "find_path_to_binary.hpp"

#if defined(__linux__)
#include <limits.h>  // IWYU pragma: keep
#include <unistd.h>
#elif defined(__APPLE__)
// ADS: on macOS after 15, the system uses '_Static_assert' in code included
// from libproc.h, and GCC only defines 'static_assert' so we define
// '_Static_assert' ourselves here if it's not already defined.
#ifndef _Static_assert
#define _Static_assert static_assert
#endif
#include <libproc.h>
#include <unistd.h>
#elif defined(_WIN32)
#include <iostream>
#include <windows.h>
#endif

#include <array>
#include <iterator>
#include <string>
#include <sys/types.h>  // for ssize_t

namespace transferase {

[[nodiscard]] auto
find_path_to_binary() -> std::string {
  static constexpr auto path_buf_len = 1024;
  std::array<char, path_buf_len> path_buf{};

#if defined(__linux__)
  static constexpr auto exe_path = "/proc/self/exe";
  const ssize_t length =
    readlink(exe_path, std::data(path_buf), path_buf_len - 1);
  if (length != -1)
    return std::string{std::data(path_buf)};
#elif defined(__APPLE__)
  const pid_t pid = getpid();
  const ssize_t length = proc_pidpath(pid, std::data(path_buf), path_buf_len);
  if (length > 0)
    return std::string{std::data(path_buf)};
#elif defined(_WIN32)
  const DWORD size =
    GetModuleFileName(nullptr, std::data(path_buf), path_buf_len);
  if (size > 0)
    return std::string{std::data(path_buf)};
#else
  (void)path_buf;
#endif
  return std::string{};
}

}  // namespace transferase
