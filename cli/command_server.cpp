// SPDX-License-Identifier: MIT; Copyright 2026 Andrew D Smith

#include "command_server.hpp"

static constexpr auto about = R"(
start a transferase server
)";

static constexpr auto description = R"(
Start a transferase server instance. The server must be provided with one
directory for methylomes and one directory for genome indexes. The methylome
directory must include pairs of methylome data and metadata files as produced
by the 'format' command. The indexes directory must include pairs of genome
index data and metadata files as produced by the 'index' command. For each
methylome in the methylomes directory, the corresponding index must be present
in the indexes directory. For example, if a methylome was analyzed using human
reference hg38, then an index for hg38 must be available. Note: the hostname
or ip address for the server needs to be used exactly by the client. If the
server is started using 'localhost' as the hostname, it will not be reachable
by any remote client. The server can run in detached mode.
)";

static constexpr auto examples = R"(
Examples:

xfr server -s localhost -d methylomes -x indexes
)";

#include "cli_common.hpp"

#include "logger.hpp"
#include "request.hpp"
#include "server.hpp"
#include "server_config.hpp"
#include "utilities.hpp"

#include "CLI11/CLI11.hpp"

#include <config.h>

#include <cstdlib>  // for EXIT_FAILURE, EXIT_SUCCESS
#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>  // std::make_shared
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <variant>  // IWYU pragma: keep
#include <vector>

[[nodiscard]] static auto
check_directory(const auto &dirname, std::error_code &ec) -> std::string {
  const auto canonical_dir = std::filesystem::canonical(dirname, ec);
  if (ec || canonical_dir.empty()) {
    spdlog::error("Failed to get canonical directory for {}: {}", dirname, ec);
    return {};
  }
  const auto is_dir = std::filesystem::is_directory(canonical_dir, ec);
  if (ec) {
    spdlog::error("Failed to identify directory {}: {}", canonical_dir.string(),
                  ec);
    return {};
  }
  if (!is_dir) {
    ec = std::make_error_code(std::errc::not_a_directory);
    spdlog::error("{}: {}", canonical_dir.string(), ec);
    return {};
  }
  return canonical_dir;
}

auto
command_server_main(const std::span<char *> args) -> int {
  static constexpr auto log_level_default = spdlog::level::level_enum::debug;
  static constexpr auto command = "server";
  static const auto usage =
    std::format("Usage: xfr {} [options]", rstrip(command));
  static const auto about_msg =
    std::format("xfr {}: {}", rstrip(command), rstrip(about));
  static const auto description_msg =
    std::format("{}\n{}", rstrip(description), rstrip(examples));

  namespace xfr = transferase;

  xfr::server_config cfg;
  cfg.min_bin_size = xfr::request::min_bin_size_default;
  cfg.max_intervals = xfr::request::max_intervals_default;
  cfg.log_level = log_level_default;
  cfg.max_resident = xfr::server_config::default_max_resident;
  cfg.n_threads = xfr::server_config::default_n_threads;
  std::string config_file;
  bool daemonize{false};

  CLI::App app{about_msg};
  app.formatter(std::make_shared<transferase_formatter>());
  app.usage(usage);
  if (std::ssize(args) >= 2)
    app.footer(description_msg);
  app.get_formatter()->column_width(column_width_default);
  app.get_formatter()->label("REQUIRED", "REQD");
  app.set_help_flag("-h,--help", "Print a detailed help message and exit");
  // clang-format off
  app.add_option("-c,--config-file", config_file,
                 "read configuration from this file")
    ->check(CLI::ExistingFile);
  app.add_option("-s,--hostname", cfg.hostname, "server hostname");
  app.add_option("-p,--port", cfg.port, "server port");
  app.add_option("-d,--methylome-dir", cfg.methylome_dir, "methylome directory")
    ->check(CLI::ExistingDirectory);
  app.add_option("-x,--index-dir", cfg.index_dir, "genome index directory")
    ->check(CLI::ExistingDirectory);
  app.add_option("-r,--max-resident", cfg.max_resident, "max resident methylomes");
  app.add_option("-t,--n-threads", cfg.n_threads, "number of threads");
  app.add_option("--min-bin-size", xfr::request::min_bin_size,
                 "minimum size of bins for queries");
  app.add_option("--max-intervals", xfr::request::max_intervals,
                 "maximum number of intervals in a query");
  app.add_option("-v,--log-level", cfg.log_level,
                 std::format("log level {}", xfr::log_level_help_str))
    ->option_text(std::format("[{}]", log_level_default))
    ->transform(CLI::CheckedTransformer(xfr::str_to_level, CLI::ignore_case));
  app.add_option("-l,--log-file", cfg.log_file,
                 "log file name");
  app.add_option("--pid-file", cfg.pid_file,
                 "Filename to use for the PID  when daemonizing");
  app.add_flag("--daemonize", daemonize, "daemonize the server");
  // clang-format on

  if (std::ssize(args) < 2) {
    std::println("{}", app.help());
    return EXIT_SUCCESS;
  }
  CLI11_PARSE(app, std::ssize(args), app.ensure_utf8(std::data(args)));

  // Attempting to load values from config file in cfg.config_file but
  // deferring error reporting as all values might have been specified on the
  // command line.
  std::error_code error;
  if (!config_file.empty()) {
    // make any assigned paths absolute so that subsequent composition with
    // any config_dir will not overwrite any relative path specified on the
    // command line.
    cfg.make_paths_absolute();
    cfg.read_config_file_no_overwrite(config_file, error);
    if (error) {
      std::println("Failed to read config file {}: {}", config_file, error);
      return EXIT_FAILURE;
    }
  }

  if (daemonize && cfg.log_file.empty()) {
    std::println("A log file with write perms is needed to daemonize");
    return EXIT_FAILURE;
  }

  std::shared_ptr<std::ostream> log_file =
    cfg.log_file.empty()
      ? std::make_shared<std::ostream>(std::cout.rdbuf())
      : std::make_shared<std::ofstream>(cfg.log_file, std::ios::app);

  const bool cfg_is_valid = cfg.validate(error);
  if (!cfg_is_valid || error) {
    spdlog::error("Invalid server configuration: {}", error);
    return EXIT_FAILURE;
  }

  const auto methylome_dir = check_directory(cfg.methylome_dir, error);
  if (error)
    return EXIT_FAILURE;

  const auto index_dir = check_directory(cfg.index_dir, error);
  if (error)
    return EXIT_FAILURE;

  if (cfg.version != VERSION)
    spdlog::warn("Version ({}) not the same as found in config file ({})",
                 VERSION, cfg.version);

  xfr::log_args(std::vector{
    std::tuple{"Config file", config_file},
    {"VERSION", VERSION},
    {"Version from config file", cfg.version},
    {"Port", cfg.port},
    {"Methylome dir", cfg.methylome_dir},
    {"Index dir", cfg.index_dir},
    {"Log file", cfg.log_file},
    {"Pid file", cfg.pid_file},
    {"Log level", std::format("{}", cfg.log_level)},
    {"N threads", std::format("{}", cfg.n_threads)},
    {"Max resident", std::format("{}", cfg.max_resident)},
    {"Min bin size", std::format("{}", cfg.min_bin_size)},
    {"Max intervals", std::format("{}", cfg.max_intervals)},
  });

  if (daemonize) {
    auto s =
      xfr::server(cfg.hostname, cfg.port, cfg.n_threads, methylome_dir,
                  index_dir, cfg.max_resident, error, daemonize, cfg.pid_file);
    if (error) {
      spdlog::error("Failure daemonizing server: {}", error);
      return EXIT_FAILURE;
    }
    s.run();
  }
  else {
    auto s = xfr::server(cfg.hostname, cfg.port, cfg.n_threads, methylome_dir,
                         index_dir, cfg.max_resident, error);
    if (error) {
      spdlog::error("Failure initializing server: {}", error);
      return EXIT_FAILURE;
    }
    s.run();
  }

  return EXIT_SUCCESS;
}
