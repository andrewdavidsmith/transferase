// SPDX-License-Identifier: MIT; Copyright 2026 Andrew D Smith

#include "connection.hpp"

#include "customize_asio.hpp"
#include "query_container.hpp"
#include "request_handler.hpp"
#include "response.hpp"
#include "transfer_stats.hpp"

#include "spdlog/spdlog.h"  // IWYU pragma: keep
#include <asio.hpp>

#include <chrono>
#include <compare>  // for operator<=
#include <cstddef>  // for std::size_t
#include <iterator>
#include <new>  // for operator new
#include <string>
#include <system_error>

namespace transferase {

auto
connection::set_deadline(const std::chrono::seconds delta) -> void {
  deadline = std::chrono::steady_clock::now() + std::chrono::seconds(delta);
}

[[nodiscard]] auto
connection::get_send_buf() const -> const char * {
  // NOLINTNEXTLINE (*-reinterpret-cast)
  return reinterpret_cast<const char *>(
    req.is_covered_request() ? std::data(resp_cov) : std::data(resp));
}

auto
connection::compute_intervals() -> void {
  if (req.is_covered_request())
    handler.intervals_get_levels(req, query, resp_hdr, resp_cov);
  else
    handler.intervals_get_levels(req, query, resp_hdr, resp);

  if (resp_hdr.status) {
    spdlog::warn("{} Error computing levels: {}", conn_id,
                 resp_hdr.status.message());
    respond_with_error();
    return;
  }

  spdlog::debug("{} Finished computing levels in intervals", conn_id);
  respond_with_header();
}

auto
connection::compute_bins() -> void {
  if (req.is_covered_request())
    handler.bins_get_levels(req, resp_hdr, resp_cov);
  else
    handler.bins_get_levels(req, resp_hdr, resp);

  if (resp_hdr.status) {
    spdlog::warn("{} Error computing levels: {}", conn_id,
                 resp_hdr.status.message());
    respond_with_error();
    return;
  }

  spdlog::debug("{} Finished computing levels in bins", conn_id);
  respond_with_header();
}

auto
connection::compute_windows() -> void {
  if (req.is_covered_request())
    handler.windows_get_levels(req, resp_hdr, resp_cov);
  else
    handler.windows_get_levels(req, resp_hdr, resp);

  if (resp_hdr.status) {
    spdlog::warn("{} Error computing levels: {}", conn_id,
                 resp_hdr.status.message());
    respond_with_error();
    return;
  }

  spdlog::debug("{} Finished computing levels in windows", conn_id);
  respond_with_header();
}

auto
connection::read_request() -> void {
  set_deadline(comm_timeout_sec);
  const auto self = shared_from_this();
  asio::async_read(
    socket, asio::buffer(req_buf), asio::transfer_exactly(request_buffer_size),
    [this, self](const auto ec, auto) {
      if (ec) {
        spdlog::warn("{} Failed to read request: {}", conn_id, ec);
        stop();
        return;
      }

      if (const auto parse_err = parse(req_buf, req); parse_err) {
        spdlog::warn("{} Request parse error: {}", conn_id, parse_err);
        resp_hdr = only_status(parse_err);
        respond_with_error();
        return;
      }

      set_deadline(work_timeout_sec);  // handle_request might need time
      spdlog::debug("{} Received request: {}", conn_id, req.summary());
      handler.handle_request(req, resp_hdr);
      if (resp_hdr.error()) {
        respond_with_error();
        return;
      }

      if (req.is_intervals_request())
        read_query();
      else if (req.is_bins_request())
        compute_bins();
      else  // if (req.is_windows_request())
        compute_windows();
    });
}

auto
connection::read_query() -> void {
  query.resize(req.aux_value);
  set_deadline(comm_timeout_sec);
  const auto self = shared_from_this();
  asio::async_read(
    socket, asio::buffer(std::data(query), query.n_bytes()),
    [this, self](const auto ec, const auto n_bytes) -> std::size_t {
      query_stats.update(n_bytes);
      set_deadline(comm_timeout_sec);
      auto completion_condition = transfer_all_higher_max();
      return is_stopped() ? 0 : completion_condition(ec, n_bytes);
    },
    [this, self](const auto ec, const auto n_bytes) {
      query_stats.update(n_bytes);
      if (ec) {
        spdlog::warn("{} Error reading query: {}", conn_id, ec);
        resp_hdr = only_status(request_error_code::error_reading_query);
        respond_with_error();
        return;
      }
      set_deadline(work_timeout_sec);
      spdlog::debug("{} Finished reading query ({})", conn_id,
                    query_stats.str());
      compute_intervals();
    });
}

auto
connection::respond_with_error() -> void {
  spdlog::warn("{} Responding with error: {}", conn_id, resp_hdr.summary());
  if (const auto comp_err = compose(resp_hdr_buf, resp_hdr); comp_err) {
    spdlog::error("{} Error responding: {}", conn_id, comp_err);
    stop();
    return;
  }

  set_deadline(comm_timeout_sec);
  const auto self = shared_from_this();
  // clang-format off
  asio::async_write(socket, asio::buffer(resp_hdr_buf),
    [this, self](const auto ec, auto) {
      if (ec)
        spdlog::error("{} Error responding: {}", conn_id, ec);
      stop();
    });
  // clang-format on
}

auto
connection::respond_with_header() -> void {
  spdlog::debug("{} Responding with header: {}", conn_id, resp_hdr.summary());
  if (const auto ec = compose(resp_hdr_buf, resp_hdr); ec) {
    spdlog::error("{} Error composing response header: {}", conn_id, ec);
    stop();
    return;
  }

  set_deadline(comm_timeout_sec);
  const auto self = shared_from_this();
  // clang-format off
  asio::async_write(socket, asio::buffer(resp_hdr_buf),
    [this, self](const auto ec, auto) {
      if (ec) {
        spdlog::warn("{} Error sending header: {}", conn_id, ec);
        stop();
        return;
      }
      respond_with_levels();
    });
  // clang-format on
}

auto
connection::respond_with_levels() -> void {
  set_deadline(comm_timeout_sec);
  const auto self = shared_from_this();
  asio::async_write(
    socket, asio::buffer(get_send_buf(), resp_hdr.n_bytes),
    // completion condition
    [this, self](const auto ec, const auto n_bytes) -> std::size_t {
      reply_stats.update(n_bytes);
      set_deadline(comm_timeout_sec);
      auto completion_condition = transfer_all_higher_max();
      return is_stopped() ? 0 : completion_condition(ec, n_bytes);
    },
    // completion token
    [this, self](const auto ec, const auto n_bytes) {
      reply_stats.update(n_bytes);
      if (ec)
        spdlog::warn("{} Error sending levels: {}", conn_id, ec);
      else
        spdlog::info("{} Response complete ({})", conn_id, reply_stats.str());
      stop();
    });
}

auto
connection::watchdog() -> void {
  auto self = shared_from_this();
  watchdog_timer.expires_at(deadline);
  watchdog_timer.async_wait([self](auto) {
    if (!self->is_stopped()) {
      if (self->deadline < std::chrono::steady_clock::now()) {
        self->timeout_happened = true;
        self->stop();
        return;
      }
      self->watchdog();
    }
  });
}

auto
connection::stop() -> void {
  if (timeout_happened)
    spdlog::warn("{} Timeout happened", conn_id);

  spdlog::debug("{} Initiating connection shutdown", conn_id);
  std::error_code ec;
  (void)socket.shutdown(asio::ip::tcp::socket::shutdown_both, ec);
  if (ec)
    spdlog::warn("{} Shutdown error: {}", conn_id, ec);

  (void)socket.close(ec);
  if (ec)
    spdlog::warn("{} Socket close error: {}", conn_id, ec);

  watchdog_timer.cancel();
}

}  // namespace transferase
