// SPDX-License-Identifier: MIT; Copyright 2026 Andrew D Smith

#include "zlib_adapter.hpp"

#include <zlib.h>

#include <algorithm>  // for std::ranges::copy_n
#include <cassert>
#include <cerrno>     // for errno
#include <cstdio>     // std::fread
#include <exception>  // for std::terminate
#include <filesystem>
#include <memory>  // for std::unique_ptr
#include <ranges>  // IWYU pragma: keep
#include <string>
#include <system_error>
#include <tuple>
#include <utility>  // std::move
#include <vector>

namespace transferase {

[[nodiscard]] auto
is_gzip_file(const std::string &filename) -> bool {
  static constexpr auto gz_magic0 = 0x1F;
  static constexpr auto gz_magic1 = 0x8B;
  const auto closer = [](FILE *fp) {
    const auto r = std::fclose(fp);  // NOLINT(cppcoreguidelines-owning-memory)
    if (r)
      std::terminate();
  };

  const std::unique_ptr<FILE, decltype(closer)> f(
    std::fopen(std::data(filename), "rb"), closer);
  if (f == nullptr)
    return false;

  // Read the first two bytes of the file
  std::array<std::uint8_t, 2> buf{};
  if (std::fread(std::data(buf), 1, 2, f.get()) != 2)
    return false;

  // Check if the first two bytes match the gzip magic number
  return (buf[0] == gz_magic0 && buf[1] == gz_magic1);
}

gzinfile::gzinfile(const std::string &filename, std::error_code &ec) :
  in{gzopen(std::data(filename), "rb")} {
  // ADS: need to check errnum by gzerror
  ec = (in == nullptr) ? zlib_adapter_error_code::z_errno
                       : zlib_adapter_error_code::ok;
}

gzinfile::~gzinfile() {
  if (in) {
    gzclose(in);
    in = nullptr;
  }
}

[[nodiscard]] auto
gzinfile::read() -> int {
  len = gzread(in, std::data(buf), buf_size);
  // ADS: check errnum from gzerror and use zlib_adapter_error_code;
  pos = 0;
  return len;
}

[[nodiscard]] auto
gzinfile::getline(std::string &line) -> gzinfile & {
  if (pos == len && !read()) {
    if (in) {
      gzclose(in);
      in = nullptr;
    }
    return *this;
  }
  line.clear();
  // NOLINTBEGIN(cppcoreguidelines-pro-bounds-constant-array-index)
  while (buf[pos] != '\n') {
    line += static_cast<char>(buf[pos++]);
    if (pos == len && !read()) {
      if (in) {
        gzclose(in);
        in = nullptr;
      }
      return *this;
    }
  }
  // NOLINTEND(cppcoreguidelines-pro-bounds-constant-array-index)
  assert(pos < buf_size);
  ++pos;  // if here, then hopefully pos < buf_size && buf[pos]=='\n'
  return *this;
}

[[nodiscard]]
auto
read_gzfile_into_buffer(const std::string &filename)
  -> std::tuple<std::vector<char>, std::error_code> {
  static constexpr auto buf_size = 1024 * 1024;

  std::error_code ec{};
  const auto filesize = std::filesystem::file_size(filename, ec);
  if (ec || filesize == 0)
    return std::make_tuple(std::vector<char>{}, ec);

  gzFile gz = gzopen(std::data(filename), "rb");
  if (!gz)
    return {std::vector<char>{}, std::make_error_code(std::errc(errno))};

  std::array<char, buf_size> buf{};
  std::vector<char> buffer;
  buffer.reserve(filesize);

  std::int32_t n_bytes{};

  // ADS: now tracking gz_error state because ZLib v1.3.2 is behaving strangely
  int errnum{};
  while (errnum == 0 && (n_bytes = gzread(gz, std::data(buf), buf_size)) > 0) {
    std::ranges::copy_n(std::data(buf), n_bytes, std::back_inserter(buffer));
    gzerror(gz, &errnum);
  }
  gzerror(gz, &errnum);
  gzclose(gz);

  return std::make_tuple(std::move(buffer),
                         std::error_code{zlib_adapter_error_code(errnum)});
}

}  // namespace transferase
