// SPDX-License-Identifier: MIT; Copyright 2026 Andrew D Smith

#include "command_merge.hpp"

static constexpr auto about = R"(
merge methylomes
)";

static constexpr auto description = R"(
The merge command takes a set of methylomes and produces a merged methylome
that would be expected if all the data were sequenced together. One way to
understand this function is to think of technical replicates that are
low-coverage and in some analyses might best be combined as though they were a
single methylome. The input methylomes to be merged must all have been
analyzed using the same reference genome. The output is a methylome: a pair of
methylome data (.m16) and metadata files (.m16.yaml) files.
)";

static constexpr auto examples = R"(
Examples:

xfr merge -o merged.m16 -i SRX0123*.m16
)";

#include "cli_common.hpp"
#include "logger.hpp"
#include "methylome.hpp"
#include "utilities.hpp"

#include "CLI11/CLI11.hpp"
#include "spdlog/spdlog.h"

#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <format>
#include <iterator>
#include <map>
#include <memory>
#include <print>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <variant>
#include <vector>

auto
command_merge_main(int argc, char *argv[]) -> int {  // NOLINT
  static constexpr auto log_level_default = log_level_t::info;
  static constexpr auto command = "merge";
  static const auto usage =
    std::format("Usage: xfr {} [options]", rstrip(command));
  static const auto about_msg =
    std::format("xfr {}: {}", rstrip(command), rstrip(about));
  static const auto description_msg =
    std::format("{}\n{}", rstrip(description), rstrip(examples));

  namespace xfr = transferase;

  const auto args = std::span(argv, argc);

  log_level_t log_level{};
  std::string methylome_dir{};
  std::string methylome_outdir{};
  std::string merged_name{};
  std::vector<std::string> methylome_names;

  CLI::App app{about_msg};
  app.formatter(std::make_shared<transferase_formatter>());
  app.usage(usage);
  if (std::ssize(args) >= 2)
    app.footer(description_msg);
  app.get_formatter()->column_width(column_width_default);
  app.get_formatter()->label("REQUIRED", "REQD");
  app.set_help_flag("-h,--help", "Print a detailed help message and exit");
  // clang-format off
  app.add_option("-m,--methylomes", methylome_names, "names of methylomes to merge");
  app.add_option("-d,--methylome-dir", methylome_dir, "input methylome directory")
    ->required()
    ->check(CLI::ExistingDirectory);
  app.add_option("-o,--output-dir", methylome_outdir, "methylome output directory")
    ->required()
    ->check(CLI::ExistingDirectory);
  app.add_option("-n,--name", merged_name, "merged methylome name")
    ->required();
  app.add_option("-v,--log-level", log_level,
                 std::format("log level {}", xfr::log_level_help_str))
    ->option_text(std::format("[{}]", log_level_default))
    ->transform(CLI::CheckedTransformer(xfr::str_to_level, CLI::ignore_case));
  // clang-format on

  if (std::ssize(args) < 2) {
    std::println("{}", app.help());
    return EXIT_SUCCESS;
  }
  CLI11_PARSE(app, std::ssize(args), app.ensure_utf8(std::data(args)));

  xfr::logger::instance(log_level, command);

  const auto n_methylomes = std::size(methylome_names);
  xfr::log_args(std::vector{
    std::tuple{"Output directory", methylome_outdir},
    {"Merged methylome name", merged_name},
    {"Methylome directory", methylome_dir},
    {"Number of methylomes to merge", std::format("{}", n_methylomes)},
  });

  std::vector<std::tuple<std::string, std::string>> filenames_to_log;
  // for (const auto [i, filename] : std::views::enumerate(methylome_names))
  std::uint32_t i = 0;
  for (const auto &filename : methylome_names) {
    filenames_to_log.emplace_back(std::format("Methylome{}", i), filename);
    ++i;
  }
  xfr::log_args(filenames_to_log);

  std::error_code error;
  double read_time{};

  // ADS: first read the last methylome in the input files list as we only
  // do n-1 merges so we need one to start with; we can't merge an
  // empty methylome, so we need a real one outside the loop
  const auto &last_methylome = methylome_names.back();
  auto read_start = std::chrono::high_resolution_clock::now();
  auto meth = xfr::methylome::read(methylome_dir, last_methylome, error);
  auto read_stop = std::chrono::high_resolution_clock::now();
  read_time += duration(read_start, read_stop);
  if (error) {
    spdlog::error("Error reading methylome {} {}: {}", methylome_dir,
                  last_methylome, error);
    return EXIT_FAILURE;
  }

  double merge_time{};

  // ADS: consider threads here; no reason not to

  // ADS: iterate through the first n-1 methylomes, merge each with the n-th
  for (const auto &name :
       methylome_names | std::views::take(n_methylomes - 1)) {
    read_start = std::chrono::high_resolution_clock::now();
    const auto tmp_meth = xfr::methylome::read(methylome_dir, name, error);
    read_stop = std::chrono::high_resolution_clock::now();
    read_time += duration(read_start, read_stop);
    if (error) {
      spdlog::error("Error reading methylome {}: {}", methylome_dir, name,
                    error);
      return EXIT_FAILURE;
    }
    const auto is_consistent = meth.is_consistent(tmp_meth);
    if (!is_consistent) {
      spdlog::error("Inconsistent metadata: {} {}", last_methylome, name);
      return EXIT_FAILURE;
    }
    const auto merge_start = std::chrono::high_resolution_clock::now();
    meth.add(tmp_meth);
    const auto merge_stop = std::chrono::high_resolution_clock::now();
    merge_time += duration(merge_start, merge_stop);
  }

  error = meth.update_metadata();
  if (error) {
    spdlog::error("Error updating metadata: {}", error);
    return EXIT_FAILURE;
  }

  const auto write_start = std::chrono::high_resolution_clock::now();
  meth.write(methylome_outdir, merged_name, error);
  const auto write_stop = std::chrono::high_resolution_clock::now();
  if (error) {
    spdlog::error("Error writing methylome {} {}: {}", methylome_outdir,
                  merged_name, error);
    return EXIT_FAILURE;
  }
  const auto write_time = duration(write_start, write_stop);

  std::vector<std::tuple<std::string, std::string>> timing_to_log{
    // clang-format off
    {"read time", std::format("{:.3}s", read_time)},
    {"merge time", std::format("{:.3}s", merge_time)},
    {"write time", std::format("{:.3}s", write_time)},
    // clang-format on
  };
  xfr::log_args(timing_to_log);

  return EXIT_SUCCESS;
}
