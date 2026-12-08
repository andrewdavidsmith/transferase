// SPDX-License-Identifier: MIT; Copyright 2026 Andrew D Smith

#include "http_client.hpp"
#include "http_error_code.hpp"
#include "http_header.hpp"

#include "indicators/indicators.hpp"

#include <curl/curl.h>
#include <curl/system.h>  // for curl_off_t

#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <format>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <string>
#include <system_error>
#include <tuple>
#include <utility>

template <typename T>
[[nodiscard]] static inline constexpr auto
as_pct(const auto a, const auto b) {
  const auto numerator = static_cast<double>(a) * 100.0;
  const auto denominator = static_cast<double>(b);
  return static_cast<T>(numerator / denominator);
}

namespace transferase {

namespace {
struct download_progress {
  static constexpr auto bar_width = 50u;
  indicators::ProgressBar bar;
  std::string label;
  double total_size{};
  std::uint32_t prev_percent{100 + 1};  // Set this to 0 to show progress
  download_progress() = default;
  explicit download_progress(const std::string &label) :
    bar{
      // clang-format off
      indicators::option::BarWidth{bar_width},
      indicators::option::Start{"["},
      indicators::option::Fill{"="},
      indicators::option::Lead{"="},
      indicators::option::Remainder{"-"},
      indicators::option::End{"]"},
      indicators::option::PostfixText{},
      // clang-format on
    } {
    bar.set_option(
      indicators::option::PostfixText{std::format("Download: {}", label)});
  }

  /// Set the size of the file being downloaded; need a setter because we
  /// usually don't know the size when instantiating the progess bar
  auto
  set_total_size(const std::size_t &sz) -> void {
    total_size = static_cast<double>(sz);
    prev_percent = 0;
  }

  auto
  update(std::uint64_t bytes_downloaded) -> void {
    const auto percent = as_pct<std::uint32_t>(bytes_downloaded, total_size);
    if (percent > prev_percent) {
      bar.set_progress(percent);
      prev_percent = percent;
    }
  }
};
}  // namespace

namespace {
struct curl_setup_teardown {
  curl_setup_teardown() {
    if (const auto r = curl_global_init(CURL_GLOBAL_DEFAULT); r != CURLE_OK)
      throw std::runtime_error(curl_easy_strerror(r));
  }
  // clang-format off
  curl_setup_teardown(const curl_setup_teardown &) = delete;
  curl_setup_teardown &operator=(const curl_setup_teardown &) = delete;
  curl_setup_teardown(curl_setup_teardown &&) noexcept = default;
  curl_setup_teardown &operator=(curl_setup_teardown &&) noexcept = default;
  ~curl_setup_teardown() { curl_global_cleanup(); }
  // clang-format on
};
}  // namespace

/// a CURLOPT_XFERINFOFUNCTION callback
static auto
progress_callback(void *p, const curl_off_t dltot, const curl_off_t dl,
                  [[maybe_unused]] const curl_off_t ultot,
                  [[maybe_unused]] const curl_off_t ul) -> int {
  // NOLINTNEXTLINE(*-reinterpret-cast)
  auto progress = reinterpret_cast<transferase::download_progress *>(p);
  if (progress->total_size == 0) {
    progress->set_total_size(dltot);
  }
  progress->update(dl);
  return 0;
}

static auto
init_download() -> void {
  static const curl_setup_teardown unused;
  (void)unused;  // NOLINT
}

[[nodiscard]] static auto
download_http(const std::string &url, const std::chrono::microseconds timeout,
              const std::string &outfile = "", const bool show_progress = false)
  -> http_header {
  static constexpr auto time_buf_size = 1024;
  using curl_uptr = std::unique_ptr<CURL, decltype(&curl_easy_cleanup)>;
  using FILE_uptr = std::unique_ptr<std::FILE, int (*)(std::FILE *)>;
  FILE_uptr f{nullptr, &std::fclose};
  const curl_uptr curl(curl_easy_init(), &curl_easy_cleanup);

  download_progress progress(outfile);
  curl_easy_setopt(curl.get(), CURLOPT_FILETIME, 1);
  curl_easy_setopt(curl.get(), CURLOPT_FAILONERROR, 1);
  using std::literals::chrono_literals::operator""ms;
  if (timeout != 0ms)
    curl_easy_setopt(curl.get(), CURLOPT_TIMEOUT, timeout);
  if (outfile.empty()) {
    curl_easy_setopt(curl.get(), CURLOPT_NOBODY, 1);
  }
  else {
    f = FILE_uptr(std::fopen(std::data(outfile), "wb"), &std::fclose);
    curl_easy_setopt(curl.get(), CURLOPT_WRITEDATA, f.get());
  }
  curl_easy_setopt(curl.get(), CURLOPT_FAILONERROR, 1L);
  curl_easy_setopt(curl.get(), CURLOPT_URL, std::data(url));
  if (show_progress) {  // setup to show progress
    curl_easy_setopt(curl.get(), CURLOPT_XFERINFOFUNCTION, progress_callback);
    curl_easy_setopt(curl.get(), CURLOPT_XFERINFODATA, &progress);
    curl_easy_setopt(curl.get(), CURLOPT_NOPROGRESS, 0L);
  }
  if (const CURLcode rc = curl_easy_perform(curl.get()); rc != CURLE_OK)
    throw std::runtime_error(curl_easy_strerror(rc));

  http_header hdr;
  std::size_t http_status_code{};
  if (const auto r = curl_easy_getinfo(curl.get(), CURLINFO_RESPONSE_CODE,
                                       &http_status_code);
      r != CURLE_OK)
    throw std::runtime_error(curl_easy_strerror(r));
  hdr.status_code = std::to_string(http_status_code);
  curl_off_t sz{};
  if (const auto r =
        curl_easy_getinfo(curl.get(), CURLINFO_CONTENT_LENGTH_DOWNLOAD_T, &sz);
      r != CURLE_OK)
    throw std::runtime_error(curl_easy_strerror(r));
  hdr.content_length = sz;
  std::time_t ts{};
  if (const auto r = curl_easy_getinfo(curl.get(), CURLINFO_FILETIME_T, &ts);
      r != CURLE_OK)
    throw std::runtime_error(curl_easy_strerror(r));

  auto buf = std::array<char, time_buf_size>{};
  struct tm tm{};
  std::ignore = localtime_r(&ts, &tm);  // localtime_r is thread-safe
  if (!std::strftime(std::data(buf), std::size(buf), "%Y-%m-%d %H:%M:%S", &tm))
    throw std::runtime_error("failed to format time from http header");
  hdr.last_modified = std::string(std::data(buf));
  return hdr;
}

static constexpr auto
get_protocol(const auto &port) {
  return port == "443" ? "https" : "http";
}

[[nodiscard]] auto
download_http(const std::string &host, const std::string &port,
              const std::string &target, const std::string &outfile,
              const std::chrono::microseconds timeout, const bool show_progress)
  -> std::tuple<http_header, std::error_code> {
  init_download();
  const auto url = std::format("{}://{}/{}", get_protocol(port), host, target);
  return {download_http(url, timeout, outfile, show_progress),
          http_error_code{}};
}

[[nodiscard]] auto
download_header_http(const std::string &host, const std::string &port,
                     const std::string &target,
                     const std::chrono::microseconds timeout) -> http_header {
  init_download();
  const auto url = std::format("{}://{}/{}", get_protocol(port), host, target);
  auto header = download_http(url, timeout);
  return header;
}

}  // namespace transferase
