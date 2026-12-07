// SPDX-License-Identifier: MIT; Copyright 2026 Andrew D Smith

#ifndef LIB_CUSTOMIZE_ASIO_HPP_
#define LIB_CUSTOMIZE_ASIO_HPP_

#include <cstddef>  // std::size_t

struct transfer_all_higher_max {
  typedef std::size_t result_type;
  template <typename Error>
  [[nodiscard]] auto
  operator()(const Error &err, std::size_t) -> std::size_t {
    return !!err ? 0 : 262144;
  }
};

#endif  // LIB_CUSTOMIZE_ASIO_HPP_
