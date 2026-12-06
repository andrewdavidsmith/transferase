// SPDX-License-Identifier: MIT; Copyright 2026 Andrew D Smith

#include "methylome_metadata.hpp"

#include "environment_utilities.hpp"
#include "nlohmann/json.hpp"

#include <cerrno>
#include <filesystem>
#include <format>
#include <fstream>
#include <string>
#include <system_error>
#include <tuple>  // for std::tie

namespace transferase {

[[nodiscard]] auto
methylome_metadata::init_env() -> std::error_code {
  std::error_code ec;
  std::tie(host, ec) = get_hostname();
  if (ec)
    return ec;
  std::tie(user, ec) = get_username();
  if (ec)
    return ec;
  version = get_version();
  creation_time = get_time_as_string();
  return {};
}

[[nodiscard]] auto
methylome_metadata::read(const std::string &json_filename, std::error_code &ec)
  -> methylome_metadata {
  std::ifstream in(json_filename);
  if (!in) {
    ec = std::make_error_code(std::errc(errno));
    return {};
  }
  const nlohmann::json data = nlohmann::json::parse(in, nullptr, false);
  if (data.is_discarded()) {
    ec = std::make_error_code(std::errc::invalid_argument);
    return {};
  }
  methylome_metadata mm = data;
  return mm;
}

[[nodiscard]]
static inline auto
make_methylome_metadata_filename(const std::string &dirname,
                                 const std::string &methylome_name) {
  const auto with_extension =
    std::format("{}{}", methylome_name, methylome_metadata::filename_extension);
  return (std::filesystem::path{dirname} / with_extension).string();
}

[[nodiscard]] auto
methylome_metadata::read(const std::string &dirname,
                         const std::string &methylome_name, std::error_code &ec)
  -> methylome_metadata {
  return read(make_methylome_metadata_filename(dirname, methylome_name), ec);
}

[[nodiscard]] auto
methylome_metadata::write(const std::string &json_filename) const
  -> std::error_code {
  std::ofstream out(json_filename);
  if (!out)
    return std::make_error_code(std::errc(errno));
  if (!(out << tostring()))
    return std::make_error_code(std::errc(errno));
  return {};
}

[[nodiscard]] auto
methylome_metadata::tostring() const -> std::string {
  static constexpr auto n_indent = 4;
  const nlohmann::json data = *this;
  return data.dump(n_indent);
}

}  // namespace transferase
