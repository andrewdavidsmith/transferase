// SPDX-License-Identifier: MIT; Copyright 2026 Andrew D Smith

#include "request_handler.hpp"

#include "genome_index.hpp"
#include "level_container.hpp"
#include "level_element.hpp"
#include "libdeflate_adapter.hpp"
#include "logger.hpp"  // IWYU pragma: keep
#include "methylome.hpp"
#include "methylome_set.hpp"
#include "query_container.hpp"  // IWYU pragma: keep
#include "request.hpp"
#include "request_type_code.hpp"
#include "response.hpp"
#include "server_error_code.hpp"

#include "spdlog/spdlog.h"

#include <cstring>
#include <iterator>
#include <memory>  // for std::shared_ptr
#include <string>
#include <system_error>
#include <utility>  // for std::unreachable
#include <vector>

namespace transferase {

[[nodiscard]] static inline auto
get_invalid_aux_error_code(const request &req) -> std::error_code {
  if (req.is_intervals_request())
    return server_error_code::too_many_intervals;
  if (req.is_bins_request())
    return server_error_code::bin_size_too_small;
  if (req.is_windows_request()) {
    return req.window_size() < request::min_window_size
             ? server_error_code::window_size_too_small
             : server_error_code::window_step_too_small;
  }
  std::unreachable();
}

auto
request_handler::handle_request(const request &req, response_header &resp_hdr)
  -> void {
  resp_hdr = {};  // clear the response header

  // verify that the request type makes sense
  if (!req.is_valid_type()) {
    spdlog::warn("Request type not valid: {}", req.request_type);
    resp_hdr.status = server_error_code::invalid_request_type;
    return;
  }

  // verify that the request type makes sense
  if (!req.is_valid_aux_value()) {
    spdlog::warn("Aux value {} invalid for request type {}", req.aux_value,
                 req.request_type);
    resp_hdr.status = get_invalid_aux_error_code(req);
    return;
  }

  // verify that the methylome names makes sense
  for (const auto &methylome_name : req.methylome_names)
    // cppcheck-suppress useStlAlgorithm
    if (!methylome::is_valid_name(methylome_name)) {
      spdlog::warn("Malformed methylome name: {}", methylome_name);
      resp_hdr.status = server_error_code::invalid_methylome_name;
      return;
    }

  std::error_code ec;
  // get one methylome so we can associate a genome with this request
  const auto methylome_name = req.methylome_names.front();
  const auto meth = methylomes.get_methylome(methylome_name, ec);
  if (ec) {
    spdlog::warn("Error reading methylome {}: {}", methylome_name, ec);
    resp_hdr.status = server_error_code::methylome_not_found;
    return;
  }

  // load the genome index (a preload)
  const auto genome_name = meth->get_genome_name();
  const auto index = indexes.get_genome_index(genome_name, ec);
  if (ec) {
    spdlog::error("Failed to load genome index for {}: {}", genome_name, ec);
    resp_hdr.status = server_error_code::index_not_found;
    return;
  }

  // confirm that the methylome size is as expected
  if (req.index_hash != meth->get_index_hash()) {
    spdlog::warn("Incorrect index_hash (provided={}, expected={})",
                 req.index_hash, meth->get_index_hash());
    resp_hdr.status = server_error_code::invalid_index_hash;
    return;
  }

  // ensure we assign the appropriate number of rows and columns
  resp_hdr.rows = req.is_intervals_request() ? req.n_intervals()
                  : req.is_bins_request()
                    ? index->get_n_bins(req.bin_size())
                    : index->get_n_windows(req.window_step());
  resp_hdr.cols = req.n_methylomes();
  // at this point we don't know n_bytes yet if we have a bins request
  resp_hdr.status = server_error_code::ok;
}

template <>
auto
request_handler::intervals_get_levels<level_element_t>(
  const request &req, const query_container &query, response_header &resp_hdr,
  level_container<level_element_t> &resp_data) -> void {
  std::error_code ec;
  resp_data.resize(resp_hdr.rows, resp_hdr.cols);
  auto col_itr = std::begin(resp_data);
  std::uint64_t index_hash = 0;  // check all methylomes use same genome
  for (const auto &methylome_name : req.methylome_names) {
    const auto meth = methylomes.get_methylome(methylome_name, ec);
    if (ec) {
      spdlog::error("Failed to load methylome {}: {}", methylome_name, ec);
      resp_hdr.status = server_error_code::methylome_not_found;
      return;
    }
    if (index_hash == 0)  // on first iteration
      index_hash = meth->get_index_hash();
    if (index_hash != meth->get_index_hash()) {
      spdlog::warn("Inconsistent index hash values found");
      resp_hdr.status = server_error_code::inconsistent_genomes;
      return;
    }
    spdlog::debug("Computing levels for methylome: {} (intervals)",
                  methylome_name);
    meth->get_levels<level_element_t>(query, col_itr);
  }
  // we know n_bytes here (for intervals, we knew it earlier)
  resp_hdr.n_bytes = sizeof(level_element_t) * resp_hdr.rows * resp_hdr.cols;
}

template <>
auto
request_handler::intervals_get_levels<level_element_covered_t>(
  const request &req, const query_container &query, response_header &resp_hdr,
  level_container<level_element_covered_t> &resp_data) -> void {
  std::error_code ec;

  resp_data.resize(resp_hdr.rows, resp_hdr.cols);
  std::uint64_t index_hash = 0;  // check all methylomes use same genome
  auto col_itr = std::begin(resp_data);
  for (const auto &methylome_name : req.methylome_names) {
    const auto meth = methylomes.get_methylome(methylome_name, ec);
    if (ec) {
      spdlog::error("Failed to load methylome {}: {}", methylome_name, ec);
      resp_hdr.status = server_error_code::methylome_not_found;
      return;
    }
    if (index_hash == 0)
      index_hash = meth->get_index_hash();
    if (index_hash != meth->get_index_hash()) {
      spdlog::warn("Inconsistent index hash values found");
      resp_hdr.status = server_error_code::inconsistent_genomes;
      return;
    }
    spdlog::debug("Computing levels for methylome: {} (intervals, covered)",
                  methylome_name);
    meth->get_levels<level_element_covered_t>(query, col_itr);
  }
  // we know n_bytes here (for intervals, we knew it earlier)
  resp_hdr.n_bytes = sizeof(level_element_t) * resp_hdr.rows * resp_hdr.cols;
}

template <>
auto
request_handler::bins_get_levels<level_element_t>(
  const request &req, response_header &resp_hdr,
  level_container<level_element_t> &resp_data) -> void {
  std::error_code ec;
  std::shared_ptr<genome_index> index = nullptr;
  std::string genome_name;

  resp_data.resize(resp_hdr.rows, resp_hdr.cols);
  auto col_itr = std::begin(resp_data);
  for (const auto &methylome_name : req.methylome_names) {
    const auto meth = methylomes.get_methylome(methylome_name, ec);
    if (ec) {
      spdlog::error("Failed to load methylome {}: {}", methylome_name, ec);
      resp_hdr.status = server_error_code::methylome_not_found;
      return;
    }
    // need genome index to know the bins
    if (index == nullptr) {
      genome_name = meth->get_genome_name();
      index = indexes.get_genome_index(genome_name, ec);
      if (ec) {
        spdlog::error("Failed to load genome index for {}: {}", genome_name,
                      ec);
        resp_hdr.status = server_error_code::index_not_found;
        return;
      }
    }
    else if (meth->get_genome_name() != genome_name) {
      spdlog::error("Inconsistent genome names for methylomes in request "
                    "(expected={}, observed={} for {})",
                    genome_name, meth->get_genome_name(), methylome_name);
      resp_hdr.status = server_error_code::bad_request;
      return;
    }
    spdlog::debug("Computing levels for methylome: {} (bins)", methylome_name);
    meth->get_levels<level_element_t>(req.bin_size(), *index, col_itr);
  }
  resp_hdr.n_bytes = sizeof(level_element_t) * resp_hdr.rows * resp_hdr.cols;
  if (compress_bins_levels) {
    std::vector<std::uint8_t> tmp;
    const auto compress_err = libdeflate_compress(resp_data.v, tmp);
    if (compress_err)
      resp_hdr.status = compress_err;
    resp_hdr.n_bytes = std::size(tmp);
    // NOLINTNEXTLINE (*-reinterpret-cast)
    std::memcpy(reinterpret_cast<std::uint8_t *>(std::data(resp_data.v)),
                std::data(tmp), std::size(tmp));
  }
}

template <>
auto
request_handler::bins_get_levels<level_element_covered_t>(
  const request &req, response_header &resp_hdr,
  level_container<level_element_covered_t> &resp_data) -> void {
  std::error_code ec;
  std::shared_ptr<genome_index> index = nullptr;
  std::string genome_name;

  resp_data.resize(resp_hdr.rows, resp_hdr.cols);
  auto col_itr = std::begin(resp_data);
  for (const auto &methylome_name : req.methylome_names) {
    const auto meth = methylomes.get_methylome(methylome_name, ec);
    if (ec) {
      spdlog::error("Failed to load methylome {}: {}", methylome_name, ec);
      resp_hdr.status = server_error_code::methylome_not_found;
      return;
    }
    // need genome index to know the bins
    if (index == nullptr) {
      genome_name = meth->get_genome_name();
      index = indexes.get_genome_index(genome_name, ec);
      if (ec) {
        spdlog::error("Failed to load genome index for {}: {}", genome_name,
                      ec);
        resp_hdr.status = server_error_code::index_not_found;
        return;
      }
    }
    else if (meth->get_genome_name() != genome_name) {
      spdlog::error("Inconsistent genome names for methylomes in request "
                    "(expected={}, observed={} for {})",
                    genome_name, meth->get_genome_name(), methylome_name);
      resp_hdr.status = server_error_code::bad_request;
      return;
    }
    spdlog::debug("Computing levels for methylome: {} (bins, covered)",
                  methylome_name);
    meth->get_levels<level_element_covered_t>(req.bin_size(), *index, col_itr);
  }
  resp_hdr.n_bytes = sizeof(level_element_t) * resp_hdr.rows * resp_hdr.cols;
  if (compress_bins_levels) {
    std::vector<std::uint8_t> tmp;
    const auto compress_err = libdeflate_compress(resp_data.v, tmp);
    if (compress_err)
      resp_hdr.status = compress_err;
    resp_hdr.n_bytes = std::size(tmp);
    // NOLINTNEXTLINE (*-reinterpret-cast)
    std::memcpy(reinterpret_cast<std::uint8_t *>(std::data(resp_data.v)),
                std::data(tmp), std::size(tmp));
  }
}

template <>
auto
request_handler::windows_get_levels<level_element_t>(
  const request &req, response_header &resp_hdr,
  level_container<level_element_t> &resp_data) -> void {
  std::error_code ec;
  std::shared_ptr<genome_index> index = nullptr;
  std::string genome_name;

  resp_data.resize(resp_hdr.rows, resp_hdr.cols);
  auto col_itr = std::begin(resp_data);
  for (const auto &methylome_name : req.methylome_names) {
    const auto meth = methylomes.get_methylome(methylome_name, ec);
    if (ec) {
      spdlog::error("Failed to load methylome {}: {}", methylome_name, ec);
      resp_hdr.status = server_error_code::methylome_not_found;
      return;
    }
    // need genome index to know the windows
    if (index == nullptr) {
      genome_name = meth->get_genome_name();
      index = indexes.get_genome_index(genome_name, ec);
      if (ec) {
        spdlog::error("Failed to load genome index for {}: {}", genome_name,
                      ec);
        resp_hdr.status = server_error_code::index_not_found;
        return;
      }
    }
    else if (meth->get_genome_name() != genome_name) {
      spdlog::error("Inconsistent genome names for methylomes in request "
                    "(expected={}, observed={} for {})",
                    genome_name, meth->get_genome_name(), methylome_name);
      resp_hdr.status = server_error_code::bad_request;
      return;
    }
    spdlog::debug("Computing levels for methylome: {} (windows)",
                  methylome_name);
    meth->get_levels<level_element_t>(req.window_size(), req.window_step(),
                                      *index, col_itr);
  }
  resp_hdr.n_bytes = sizeof(level_element_t) * resp_hdr.rows * resp_hdr.cols;
  if (compress_bins_levels) {
    std::vector<std::uint8_t> tmp;
    const auto compress_err = libdeflate_compress(resp_data.v, tmp);
    if (compress_err)
      resp_hdr.status = compress_err;
    resp_hdr.n_bytes = std::size(tmp);
    // NOLINTNEXTLINE (*-reinterpret-cast)
    std::memcpy(reinterpret_cast<std::uint8_t *>(std::data(resp_data.v)),
                std::data(tmp), std::size(tmp));
  }
}

template <>
auto
request_handler::windows_get_levels<level_element_covered_t>(
  const request &req, response_header &resp_hdr,
  level_container<level_element_covered_t> &resp_data) -> void {
  std::error_code ec;
  std::shared_ptr<genome_index> index = nullptr;
  std::string genome_name;

  resp_data.resize(resp_hdr.rows, resp_hdr.cols);
  auto col_itr = std::begin(resp_data);
  for (const auto &methylome_name : req.methylome_names) {
    const auto meth = methylomes.get_methylome(methylome_name, ec);
    if (ec) {
      spdlog::error("Failed to load methylome {}: {}", methylome_name, ec);
      resp_hdr.status = server_error_code::methylome_not_found;
      return;
    }
    // need genome index to know the windows
    if (index == nullptr) {
      genome_name = meth->get_genome_name();
      index = indexes.get_genome_index(genome_name, ec);
      if (ec) {
        spdlog::error("Failed to load genome index for {}: {}", genome_name,
                      ec);
        resp_hdr.status = server_error_code::index_not_found;
        return;
      }
    }
    else if (meth->get_genome_name() != genome_name) {
      spdlog::error("Inconsistent genome names for methylomes in request "
                    "(expected={}, observed={} for {})",
                    genome_name, meth->get_genome_name(), methylome_name);
      resp_hdr.status = server_error_code::bad_request;
      return;
    }
    spdlog::debug("Computing levels for methylome: {} (windows, covered)",
                  methylome_name);
    meth->get_levels<level_element_covered_t>(
      req.window_size(), req.window_step(), *index, col_itr);
  }
  resp_hdr.n_bytes = sizeof(level_element_t) * resp_hdr.rows * resp_hdr.cols;
  if (compress_bins_levels) {
    std::vector<std::uint8_t> tmp;
    const auto compress_err = libdeflate_compress(resp_data.v, tmp);
    if (compress_err)
      resp_hdr.status = compress_err;
    resp_hdr.n_bytes = std::size(tmp);
    // NOLINTNEXTLINE (*-reinterpret-cast)
    std::memcpy(reinterpret_cast<std::uint8_t *>(std::data(resp_data.v)),
                std::data(tmp), std::size(tmp));
  }
}

}  // namespace transferase
