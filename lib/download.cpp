// SPDX-License-Identifier: MIT; Copyright 2026 Andrew D Smith

#include "download.hpp"

#include "http_client.hpp"
#include "http_header.hpp"

#include <cerrno>
#include <chrono>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <print>    // IWYU pragma: keep
#include <sstream>  // IWYU pragma: keep
#include <string>
#include <system_error>
#include <tuple>  // IWYU pragma: keep
#include <unordered_map>

namespace transferase {

[[nodiscard]]
auto
download(const download_request &dr)
  -> std::tuple<std::unordered_map<std::string, std::string>, std::error_code> {
  namespace fs = std::filesystem;
  const auto outdir = fs::path{dr.outdir};
  const auto outfile = outdir / fs::path(dr.target).filename();

  std::unordered_map<std::string, std::string> m;

  {
    std::error_code out_ec;
    if (fs::exists(outdir) && !fs::is_directory(outdir)) {
      out_ec = std::make_error_code(std::errc::file_exists);
      return {m, out_ec};
    }
    if (!fs::exists(outdir)) {
      const bool made_dir = fs::create_directories(outdir, out_ec);
      if (!made_dir)
        return {m, out_ec};
    }
    const std::ofstream out_test(outfile);
    if (!out_test) {
      out_ec = std::make_error_code(std::errc(errno));
      return {m, out_ec};
    }
    const bool remove_ok = fs::remove(outfile, out_ec);
    if (!remove_ok)
      return {m, out_ec};
  }

  const auto [header, error] = download_http(
    dr.host, dr.port, dr.target, outfile, dr.timeout, dr.show_progress);

  if (error)
    return {m, error};

  m.emplace("status", header.status_code);
  m.emplace("last-modified", header.last_modified);
  m.emplace("content-length", std::to_string(header.content_length));

  return {m, error};
}

/// Get the timestamp for a remote file
[[nodiscard]]
auto
get_timestamp(const download_request &dr)
  -> std::chrono::time_point<std::chrono::file_clock> {
  static constexpr auto http_time_format = "%a, %d %b %Y %H:%M:%S GMT";
  const auto header =
    download_header_http(dr.host, dr.port, dr.target, dr.timeout);
  // clang-format off
  struct tm t{};
  // clang-format on
  strptime(std::data(header.last_modified), http_time_format, &t);
  const auto stime = std::chrono::system_clock::from_time_t(std::mktime(&t));
  return std::chrono::file_clock::from_sys(stime);
}

}  // namespace transferase
