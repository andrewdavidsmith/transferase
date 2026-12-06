/* MIT License
 *
 * Copyright (c) 2024 Andrew D Smith
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#include "environment_utilities.hpp"

#include <config.h>

// getpwuid_r
#include <pwd.h>
#include <unistd.h>  // for getuid, gethostname

#include <array>
#include <cerrno>
#include <chrono>
#include <format>
#include <iterator>
#include <string>
#include <system_error>
#include <tuple>

namespace transferase {

[[nodiscard]] auto
get_username() -> std::tuple<std::string, std::error_code> {
  // ADS: long code here; static needs it for threadsafe
  constexpr auto bufsize{1024};
  struct passwd pwd;                // NOLINT
  struct passwd *result = nullptr;  // NOLINT(misc-const-correctness)
  std::array<char, bufsize> buf{};
  const auto s = getpwuid_r(getuid(), &pwd, std::data(buf), bufsize, &result);
  if (result == nullptr)
    return {std::string{},
            std::make_error_code(s == 0 ? std::errc::invalid_argument
                                        : std::errc(errno))};
  // ADS: pw_name below might be better as pw_gecos
  return std::make_tuple(std::string(pwd.pw_name), std::error_code{});
}

[[nodiscard]] auto
get_time_as_string() -> std::string {
  const auto now{std::chrono::system_clock::now()};
  const std::chrono::year_month_day ymd{
    std::chrono::floor<std::chrono::days>(now)};
  const std::chrono::hh_mm_ss hms{
    std::chrono::floor<std::chrono::seconds>(now) -
    std::chrono::floor<std::chrono::days>(now)};
  return std::format("{:%F} {:%T}", ymd, hms);
}

[[nodiscard]] auto
get_hostname() -> std::tuple<std::string, std::error_code> {
  static constexpr auto hostname_max = 64;
  std::array<char, hostname_max> host{};
  const int result = gethostname(std::data(host), hostname_max);
  if (result)
    return {std::string{}, std::make_error_code(std::errc(errno))};
  return {std::string{std::data(host)}, std::error_code{}};
}

[[nodiscard]] auto
get_version() -> std::string {
  return VERSION;
}

}  // namespace transferase
