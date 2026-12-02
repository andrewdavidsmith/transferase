// SPDX-License-Identifier: MIT; Copyright 2026 Andrew D Smith

#include "command_index.hpp"

static constexpr auto about = R"(
make an index for a given reference genome
)";

static constexpr auto description = R"(
The genome index is used to accelerate searches within methylomes and must be
created from the same reference genome that was used originally to map the
reads and generate the single-CpG methylation levels. The order of chromosomes
within the reference genome is not relevant as long as each chromosome is
correct. The index is in two files, one a binary file (size just over 100MB
for hg38), and the other a metadata file in JSON format file that can be
examined with any JSON formatter (e.g., jq or json_pp).  These two files must
reside together in the same directory.
)";

static constexpr auto examples = R"(
Examples:

xfr index -v debug -x /path/to/index_directory -g hg38.fa
)";

#include <stdlib.h>  // for EXIT_FAILURE, EXIT_SUCCESS
#include <spdlog/spdlog.h>
#include <chrono>
#include <format>
#include <map>
#include <memory>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <variant>  // IWYU pragma: keep
#include <vector>
#include <iterator>

#include "cli_common.hpp"
#include "genome_index.hpp"
#include "logger.hpp"
#include "utilities.hpp"
#include "CLI11/CLI11.hpp"

auto
command_index_main(int argc, char *argv[]) -> int {  // NOLINT
  auto args = std::span(argv, argc);
  static constexpr auto log_level_default = spdlog::level::level_enum::info;
  static constexpr auto command = "index";
  static const auto usage =
    std::format("Usage: xfr {} [options]", rstrip(command));
  static const auto about_msg =
    std::format("xfr {}: {}", rstrip(command), rstrip(about));
  static const auto description_msg =
    std::format("{}\n{}", rstrip(description), rstrip(examples));

  namespace xfr = transferase;

  std::string genome_filename{};
  std::string index_file{};
  std::string index_directory{};
  spdlog::level::level_enum log_level{log_level_default};

  CLI::App app{about_msg};
  app.formatter(std::make_shared<transferase_formatter>());
  app.usage(usage);
  if (std::ssize(args) >= 2)
    app.footer(description_msg);
  app.get_formatter()->column_width(column_width_default);
  app.get_formatter()->label("REQUIRED", "REQD");
  app.set_help_flag("-h,--help", "Print a detailed help message and exit");
  // clang-format off
  app.add_option("-g,--genome", genome_filename,
                 "genome_file")->required();
  app.add_option("-x,--index-dir", index_directory,
                 "index output directory")->required();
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

  xfr::log_args(std::vector{
    std::tuple{"Genome", genome_filename},
    {"Index directory", index_directory},
  });

  std::error_code error;
  const auto genome_name =
    xfr::genome_index::parse_genome_name(genome_filename, error);
  if (error) {
    spdlog::error("Failed to parse genome name from: {}", genome_filename);
    return EXIT_FAILURE;
  }
  spdlog::info("Identified genome name: {}", genome_name);

  const auto constr_start = std::chrono::high_resolution_clock::now();
  const auto index =
    xfr::genome_index::make_genome_index(genome_filename, error);
  const auto constr_stop = std::chrono::high_resolution_clock::now();
  if (error) {
    if (error == std::errc::no_such_file_or_directory)
      spdlog::error("Genome file not found: {}", genome_filename);
    else
      spdlog::error("Error constructing index: {}", error);
    return EXIT_FAILURE;
  }
  spdlog::debug("Index construction time: {:.3}s",
                duration(constr_start, constr_stop));

  // Check on the output directory; if it doesn't exist, make it
  validate_output_directory(index_directory, error);
  if (error) {
    spdlog::error("Terminating due to error");
    return EXIT_FAILURE;
  }

  index.write(index_directory, genome_name, error);
  if (error) {
    spdlog::error("Error writing cpg index {} {}: {}", index_directory,
                  genome_name, error);
    return EXIT_FAILURE;
  }
  spdlog::info("Completed index construction");

  return EXIT_SUCCESS;
}
