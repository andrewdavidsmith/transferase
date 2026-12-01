// SPDX-License-Identifier: MIT; Copyright 2026 Andrew D Smith

#ifndef LIB_SERVER_HPP_
#define LIB_SERVER_HPP_

#include "request_handler.hpp"

#include <asio.hpp>

#include <atomic>
#include <cstdint>
#include <string>
#include <system_error>

namespace transferase {

struct server {
  server(const server &) = delete;
  server &
  operator=(const server &) = delete;

  server(const std::string &address, const std::string &port,
         const std::uint32_t n_threads, const std::string &methylome_dir,
         const std::string &index_file_dir,
         const std::uint32_t max_live_methylomes, std::error_code &ec);

  server(const std::string &address, const std::string &port,
         const std::uint32_t n_threads, const std::string &methylome_dir,
         const std::string &index_file_dir,
         const std::uint32_t max_live_methylomes, std::error_code &ec,
         [[maybe_unused]] const bool daemonize,
         const std::string &pid_filename);

  // clang-format off
  auto run() -> void;
  auto do_accept() -> void;  // do async accept operation
  auto do_await_stop() -> void;  // wait for request to stop server
  auto do_daemon_await_stop() -> void;  // same but for daemon mode
  // clang-format on

  std::uint32_t n_threads{};
  asio::io_context ioc;                  // performs async ops
  asio::signal_set signals;              // registers termination signals
  asio::ip::tcp::acceptor acceptor;      // listens for connections
  request_handler handler;               // handles incoming requests
  std::atomic_uint32_t connection_id{};  // incremented per thread
  std::string pid_filename;
};

}  // namespace transferase

#endif  // LIB_SERVER_HPP_
