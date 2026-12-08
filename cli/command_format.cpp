// SPDX-License-Identifier: MIT; Copyright 2026 Andrew D Smith

#include "command_format.hpp"

#include "spdlog/spdlog.h"

static constexpr auto about = R"(
convert single-CpG methylation levels into methylome format
)";

static constexpr auto description = R"(
The methylome format is a small representation of single-CpG methylation levels
that allows for summary statistics to be quickly computed for genomic
intervals. The methylome format involves two files.  The methylome data is a
binary file with size just over 100MB for the human genome and it should have
the extension '.m16'. The methylome metadata is a small JSON format file (on a
single line) that can easily be examined with any JSON formatter (e.g., jq or
json_pp). These two files reside in the same directory. If xfr is used remotely,
the methylome will reside on the server. If you are analyzing your own DNA
methylation data, you will need to format your methylomes with this command.
)";

static constexpr auto examples = R"(
Examples:

xfr format -g hg38 -d output_dir -m SRX012345.xsym.gz
)";

#include <cctype>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <format>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <print>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <type_traits>  // for std::true_type
#include <unordered_map>
#include <utility>
#include <variant>  // IWYU pragma: keep
#include <vector>

#include "CLI11/CLI11.hpp"
#include "cli_common.hpp"
#include "client_config.hpp"
#include "counts_file_format.hpp"
#include "genome_index.hpp"
#include "genome_index_data.hpp"
#include "genome_index_metadata.hpp"
#include "logger.hpp"
#include "methylome.hpp"
#include "methylome_data.hpp"
#include "methylome_metadata.hpp"
#include "utilities.hpp"
#include "zlib_adapter.hpp"

// NOLINTNEXTLINE(misc-use-internal-linkage)
enum class counts_file_format_error_code : std::uint8_t {
  // clang-format off
  ok                                     = 0,
  xcounts_file_open_failure              = 1,
  xcounts_file_header_failure            = 2,
  xcounts_file_chromosome_not_found      = 3,
  xcounts_file_incorrect_chromosome_size = 4,
  // clang-format on
};

template <>
struct std::is_error_code_enum<counts_file_format_error_code>
  : public std::true_type {};

// NOLINTNEXTLINE(misc-use-internal-linkage)
struct counts_file_format_error_code_category : std::error_category {
  // clang-format off
  [[nodiscard]] auto name() const noexcept -> const char * override {
    return "counts_file_format_error_code";
  }

  [[nodiscard]] auto
  message(const int condition) const -> std::string override {
    using std::string_literals::operator""s;
    switch (condition) {
    case 0: return "ok"s;
    case 1: return "failed to open methylome file"s;
    case 2: return "failed to parse xcounts header"s;
    case 3: return "failed to find chromosome in xcounts header"s;
    case 4: return "incorrect chromosome size"s;
    default: return "unknown error"s;
    }
    std::unreachable();  // unreachable
  }
  // clang-format on
};

static inline auto
make_error_code(counts_file_format_error_code e) -> std::error_code {
  static const auto category = counts_file_format_error_code_category{};
  return {std::to_underlying(e), category};
}

namespace transferase {

static inline auto
skip_absent_cpgs(const std::uint64_t end_pos, const genome_index_data::vec &idx,
                 std::uint32_t cpg_idx_in) -> std::uint32_t {
  const std::uint32_t first_idx = cpg_idx_in;
  while (cpg_idx_in < std::size(idx) && idx[cpg_idx_in] < end_pos)
    ++cpg_idx_in;
  return cpg_idx_in - first_idx;
}

static inline auto
get_ch_id(const genome_index_metadata &meta, const std::string &chrom_name)
  -> std::int32_t {
  const auto ch_id = meta.chrom_index.find(chrom_name);
  if (ch_id == cend(meta.chrom_index))
    return -1;
  return ch_id->second;
}

// ADS: this function is tied to the specifics of dnmtools::xcounts
// code, and likely needs a review
static auto
verify_header_line(const genome_index_metadata &meta, const std::string &line)
  -> std::error_code {
  using namespace std::literals;  // NOLINT
  static constexpr auto DNMTOOLS_IDENTIFIER = "#DNMTOOLS"sv;
  // ignore the version line and the header end line
  if (line.starts_with(DNMTOOLS_IDENTIFIER) || std::size(line) == 1)
    return counts_file_format_error_code::ok;
  // parse the chrom and its size
  std::string chrom;
  std::uint64_t chrom_size{};
  std::istringstream iss{line};
  if (!(iss >> chrom >> chrom_size))
    return counts_file_format_error_code::xcounts_file_header_failure;

  chrom = chrom.substr(1);  // remove leading '#'

  // validate the chromosome order is consistent between the index and
  // methylome transferase file
  const auto order_itr = meta.chrom_index.find(chrom);
  if (order_itr == cend(meta.chrom_index))
    return counts_file_format_error_code::xcounts_file_chromosome_not_found;

  // validate that the chromosome size is the same between the index
  // and the methylome transferase file
  const auto size_itr = meta.chrom_size[order_itr->second];
  if (chrom_size != size_itr)
    return counts_file_format_error_code::
      xcounts_file_incorrect_chromosome_size;

  return counts_file_format_error_code::ok;
}

static auto
process_cpg_sites_xcounts(const std::string &infile, const genome_index &index)
  -> std::tuple<methylome_data, std::error_code> {
  const genome_index_metadata &index_meta = index.meta;
  const auto begin_positions = std::cbegin(index.data.positions);

  std::error_code err;
  gzinfile mf(infile, err);
  if (err != zlib_adapter_error_code::ok) {
    spdlog::error("Error reading xcounts file: {}", infile);
    return {methylome_data{}, err};
  }

  std::uint32_t cpg_idx_in{};  // index of current input cpg position
  std::uint64_t pos = std::numeric_limits<std::uint64_t>::max();

  std::vector<genome_index_data::vec>::const_iterator positions{};

  // ADS: if optimization is needed, this can be flattened here to
  // avoid a copy later
  std::vector<methylome_data::vec> cpgs;
  for (const auto n_cpgs_chrom : index_meta.get_n_cpgs_chrom())
    // cppcheck-suppress useStlAlgorithm
    cpgs.emplace_back(n_cpgs_chrom);

  std::uint32_t cpg_idx_out{};

  methylome_data::vec::iterator cpgs_itr;

  std::string line;
  while (mf.getline(line)) {
    if (line[0] == '#') {
      // consistency check between reference used for the index and
      // reference used for the methylome
      if (err = verify_header_line(index_meta, line); err) {
        spdlog::error("Error parsing xcounts header line: {} ({})", line, err);
        return {methylome_data{}, err};
      }
      continue;  // ADS: early loop exit
    }
    if (!std::isdigit(line[0])) {  // check for new chromosome
      const std::int32_t ch_id = get_ch_id(index_meta, line);
      if (ch_id < 0) {
        spdlog::error("Failed to find chromosome in index: {}", line);
        return {
          methylome_data{},
          counts_file_format_error_code::xcounts_file_chromosome_not_found};
      }
      cpg_idx_out = 0;

      positions = begin_positions + ch_id;
      pos = 0;         // position in genome
      cpg_idx_in = 0;  // index of current cpg site

      cpgs_itr = std::begin(cpgs[ch_id]);
    }
    else {
      std::uint32_t pos_step = 0, n_meth = 0, n_unmeth = 0;
      // NOLINTBEGIN(*-pointer-arithmetic)
      const auto end_line = std::data(line) + std::size(line);
      auto res = std::from_chars(std::data(line), end_line, pos_step);
      res = std::from_chars(res.ptr + 1, end_line, n_meth);
      res = std::from_chars(res.ptr + 1, end_line, n_unmeth);
      // NOLINTEND(*-pointer-arithmetic)
      // ADS: check for errors here

      const auto curr_pos = pos + pos_step;
      if (pos + 1 < curr_pos) {
        const auto n_skips = skip_absent_cpgs(curr_pos, *positions, cpg_idx_in);
        cpg_idx_out += n_skips;
        cpg_idx_in += n_skips;
      }

      // ADS: prevent counts from overflowing
      conditional_round_to_fit<mcount_t>(n_meth, n_unmeth);

      *(cpgs_itr + cpg_idx_out++) = {n_meth, n_unmeth};

      pos = curr_pos;
      ++cpg_idx_in;
    }
  }

  methylome_data::vec cpgs_flat;
  cpgs_flat.reserve(index_meta.n_cpgs);
  for (const auto &c : cpgs)
    cpgs_flat.insert(std::end(cpgs_flat), std::cbegin(c), std::cend(c));

  // tuple is move-returned, but making the tuple would copy
  return {methylome_data{std::move(cpgs_flat)}, std::error_code{}};
}

static auto
process_cpg_sites_counts(const std::string &infile, const genome_index &index)
  -> std::tuple<methylome_data, std::error_code> {
  const genome_index_metadata &index_meta = index.meta;
  const auto begin_positions = std::cbegin(index.data.positions);

  std::error_code err;
  gzinfile mf(infile, err);
  if (err != zlib_adapter_error_code::ok) {
    spdlog::error("Error reading counts file: {}", infile);
    return {methylome_data{}, err};
  }

  std::uint32_t cpg_idx_in{};  // index of current input cpg position
  std::uint64_t pos = std::numeric_limits<std::uint64_t>::max();

  std::vector<genome_index_data::vec>::const_iterator positions{};

  // ADS: if optimization is needed, this can be flattened here to
  // avoid a copy later
  std::vector<methylome_data::vec> cpgs;
  for (const auto n_cpgs_chrom : index_meta.get_n_cpgs_chrom())
    // cppcheck-suppress useStlAlgorithm
    cpgs.emplace_back(n_cpgs_chrom);

  std::uint32_t cpg_idx_out{};

  methylome_data::vec::iterator cpgs_itr;

  std::string prev_chrom;
  std::string line;
  bool parse_success{true};
  while (parse_success && mf.getline(line)) {
    if (line[0] == '#')
      continue;
    const auto end_of_chrom = line.find_first_of(" \t");
    std::string chrom{line.substr(0, end_of_chrom)};
    if (chrom != prev_chrom) {  // check for new chromosome
      const std::int32_t ch_id = get_ch_id(index_meta, chrom);
      if (ch_id < 0) {
        spdlog::error("Failed to find chromosome in index: {}", line);
        return {
          methylome_data{}, /* ADS: fix this */
          counts_file_format_error_code::xcounts_file_chromosome_not_found};
      }
      cpg_idx_out = 0;

      positions = begin_positions + ch_id;
      pos = 0;         // position in genome
      cpg_idx_in = 0;  // index of current cpg site

      cpgs_itr = std::begin(cpgs[ch_id]);
      prev_chrom = std::move(chrom);
    }
    std::uint32_t curr_pos = 0, n_meth = 0, n_unmeth = 0;
    parse_success = parse_counts_line(line, curr_pos, n_meth, n_unmeth);

    if (pos + 1 < curr_pos) {
      const auto n_skips = skip_absent_cpgs(curr_pos, *positions, cpg_idx_in);
      cpg_idx_out += n_skips;
      cpg_idx_in += n_skips;
    }

    // ADS: prevent counts from overflowing
    conditional_round_to_fit<mcount_t>(n_meth, n_unmeth);

    *(cpgs_itr + cpg_idx_out++) = {n_meth, n_unmeth};

    pos = curr_pos;
    ++cpg_idx_in;
  }

  methylome_data::vec cpgs_flat;
  cpgs_flat.reserve(index_meta.n_cpgs);
  for (const auto &c : cpgs)
    cpgs_flat.insert(std::end(cpgs_flat), std::cbegin(c), std::cend(c));

  // tuple is move-returned, but making the tuple would copy
  return {methylome_data{std::move(cpgs_flat)}, std::error_code{}};
}

}  // namespace transferase

auto
command_format_main(int argc, char *argv[]) -> int {  // NOLINT(*-c-arrays)
  const auto command_start = std::chrono::high_resolution_clock::now();
  static constexpr auto log_level_default = spdlog::level::level_enum::info;
  static constexpr auto command = "format";
  static const auto usage =
    std::format("Usage: xfr {} [options]", rstrip(command));
  static const auto about_msg =
    std::format("xfr {}: {}", rstrip(command), rstrip(about));
  static const auto description_msg =
    std::format("{}\n{}", rstrip(description), rstrip(examples));

  namespace xfr = transferase;

  auto args = std::span(argv, argc);

  std::string config_dir{};
  std::string index_dir{};
  std::string genome_name{};
  std::string methylation_input{};
  std::string methylome_name{};
  std::string methylome_dir{};
  spdlog::level::level_enum log_level{log_level_default};
  bool zip{};

  std::error_code error;
  const std::string default_config_dir =
    xfr::client_config::get_default_config_dir(error);
  if (error) {
    std::println("Failed to identify default config dir: {}", error);
    return EXIT_FAILURE;
  }

  CLI::App app{about_msg};
  app.formatter(std::make_shared<transferase_formatter>());
  app.usage(usage);
  if (std::ssize(args) >= 2)
    app.footer(description_msg);
  app.get_formatter()->column_width(column_width_default);
  app.get_formatter()->label("REQUIRED", "REQD");

  // clang-format off
  app.set_help_flag("-h,--help", "Print a detailed help message and exit");
  const auto config_dir_opt =
    app.add_option("-c,--config-dir", config_dir,
                   "specify a config directory")
    ->option_text("TEXT:DIR")
    ->check(CLI::ExistingDirectory);
  app.add_option("-m,--meth-file", methylation_input,
                 "methylation input file")
    ->required();
  app.add_option("-x,--index-dir", index_dir, "genome index directory")
    ->option_text("TEXT:DIR")
    ->excludes(config_dir_opt)
    ->check(CLI::ExistingDirectory);
  app.add_option("-d,--methylome-dir", methylome_dir, "methylome output directory")
    ->required();
  app.add_option("-g,--genome", genome_name, "genome name")
    ->required();
  app.add_flag("-z,--zip", zip, "zip the output");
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
    std::tuple{"Config dir", config_dir},
    {"Index dir", index_dir},
    {"Genome name", genome_name},
    {"Methylation input", methylation_input},
    {"Methylome name", methylome_name},
    {"Methylome dir", methylome_dir},
    {"Compress output", std::format("{}", zip)},
  });

  methylome_name = xfr::methylome::parse_methylome_name(methylation_input);

  if (index_dir.empty()) {
    spdlog::debug("Index dir not specified. Looking for value in config");
    if (config_dir.empty()) {
      config_dir = default_config_dir;
      spdlog::debug("Config dir not specified. Using default: {}", config_dir);
    }
    const xfr::client_config config(config_dir, error);
    if (error) {
      spdlog::error("Error reading config dir: {}", error);
      return EXIT_FAILURE;
    }
    index_dir = config.get_index_dir();
    spdlog::debug("Using index dir: {}", index_dir);
  }

  const auto index = xfr::genome_index::read(index_dir, genome_name, error);
  if (error) {
    spdlog::error("Failed to read genome index {} {}: {}", index_dir,
                  genome_name, error);
    return EXIT_FAILURE;
  }

  const auto [format_id, format_err] =
    xfr::get_meth_file_format(methylation_input);
  if (format_err || format_id == xfr::counts_file_format::unknown) {
    spdlog::error("Failed to identify file type for: {}", methylation_input);
    return EXIT_FAILURE;
  }
  spdlog::info("Input file format: {}", format_id);

  auto [meth_data, meth_data_err] =
    (format_id == xfr::counts_file_format::xcounts)
      ? process_cpg_sites_xcounts(methylation_input, index)
      : process_cpg_sites_counts(methylation_input, index);

  if (meth_data_err) {
    spdlog::error("Error generating methylome: {}", meth_data_err);
    return EXIT_FAILURE;
  }

  xfr::methylome meth{std::move(meth_data), xfr::methylome_metadata{}};

  error = meth.init_metadata(index);
  if (error) {
    spdlog::error("Error initializing methylome metadata: {}", error);
    return EXIT_FAILURE;
  }

  // ADS: this is where compression status is determined, and then
  // effected as data is written
  meth.meta.is_compressed = zip;

  // Check on the output directory; if it doesn't exist, make it
  validate_output_directory(methylome_dir, error);
  if (error) {
    spdlog::error("Terminating due to error");
    return EXIT_FAILURE;
  }

  meth.write(methylome_dir, methylome_name, error);
  if (error) {
    spdlog::error("Error writing methylome {} {}: {}", methylome_dir,
                  methylome_name, error);
    return EXIT_FAILURE;
  }

  const auto command_stop = std::chrono::high_resolution_clock::now();
  spdlog::debug("Total methylome format time: {:.3}s",
                duration(command_start, command_stop));

  return EXIT_SUCCESS;
}
