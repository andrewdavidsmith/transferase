// SPDX-License-Identifier: MIT; Copyright 2026 Andrew D Smith

static constexpr auto app_description =
  R"(transferase: analyze methbase methylomes
)";

#include "cli_common.hpp"
#include "command_check.hpp"
#include "command_compress.hpp"
#include "command_config.hpp"
#include "command_format.hpp"
#include "command_index.hpp"
#include "command_list.hpp"
#include "command_merge.hpp"
#include "command_query.hpp"
#include "command_select.hpp"
#include "command_server.hpp"
#include "command_server_config.hpp"

#include <config.h>
#include <license.h>

#include <CLI11/CLI11.hpp>

#include <cstdlib>
#include <exception>
#include <functional>
#include <iterator>
#include <memory>
#include <print>
#include <span>
#include <string>
#include <vector>

int
main(int argc, char *argv[]) {  // NOLINT(*-c-arrays)
  try {
    const std::span args(argv, argc);

    CLI::App app{app_description};
    argv = app.ensure_utf8(argv);
    app.usage("Usage: xfr command [OPTIONS]");
    // if (argc >= 2)
    //   app.footer(description);

    // NOLINTBEGIN(cppcoreguidelines-avoid-magic-numbers)
    app.formatter(std::make_shared<transferase_formatter>());
    app.get_formatter()->column_width(16);
    app.get_formatter()->long_option_alignment_ratio(0.2);
    // NOLINTEND(cppcoreguidelines-avoid-magic-numbers)

    app.require_subcommand(0, 1);
    app.allow_extras();
    app.set_help_flag("");

    // clang-format off
    // NOLINTBEGIN(cppcoreguidelines-avoid-c-arrays,cppcoreguidelines-pro-bounds-pointer-arithmetic)
    app.add_subcommand("config", "configure a client for remote queries")
      ->callback([&]{command_config_main(argc - 1, argv + 1);});
    app.add_subcommand("server-config", "generate a server config file")
      ->callback([&]{command_server_config_main(argc - 1, argv + 1);});
    app.add_subcommand("list", "list methylome or indexs in a directory")
      ->callback([&]{command_list_main(argc - 1, argv + 1);});
    app.add_subcommand("select", "select methylomes from those available")
      ->callback([&]{command_select_main(argc - 1, argv + 1);});
    app.add_subcommand("index", "make an index for a reference genome")
      ->callback([&]{command_index_main(argc - 1, argv + 1);});
    app.add_subcommand("format", "format a methylome file")
      ->callback([&]{command_format_main(argc - 1, argv + 1);});
    app.add_subcommand("check", "perform checks on methylome and index files")
      ->callback([&]{command_check_main(argc - 1, argv + 1);});
    app.add_subcommand("merge", "merge a set of transferase format methylomes")
      ->callback([&]{command_merge_main(argc - 1, argv + 1);});
    app.add_subcommand("compress", "make an transferase format methylome smaller")
      ->callback([&]{command_compress_main(argc - 1, argv + 1);});
    app.add_subcommand("query", "query methylation levels")
      ->callback([&]{command_query_main(argc - 1, argv + 1);});
    app.add_subcommand("server", "run a server to respond to lookup queries")
      ->callback([&]{command_server_main(argc - 1, argv + 1);});
    // direct options
    app.set_version_flag("--version", VERSION, "print program version")
      ->callback_priority(CLI::CallbackPriority::FirstPreHelp);
    app.add_flag("--license", [&](auto) {
      std::print("{}", license_text); throw CLI::Success(); },
      "print full license")
      ->callback_priority(CLI::CallbackPriority::FirstPreHelp);
    // NOLINTEND(cppcoreguidelines-avoid-c-arrays,cppcoreguidelines-pro-bounds-pointer-arithmetic)
    // clang-format on

    if (std::ssize(args) == 1) {
      std::println("{}", app.help());
      return EXIT_SUCCESS;
    }
    CLI11_PARSE(app, std::ssize(args), std::data(args));

    if (!app.get_subcommands().empty())
      return EXIT_SUCCESS;
    std::println("unrecognized command: {}", args[1]);
  }
  catch (const std::exception &e) {
    std::println("{}", e.what());
  }
  return EXIT_FAILURE;
}
