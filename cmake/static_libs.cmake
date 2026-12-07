# SPDX-License-Identifier: MIT; Copyright 2026 Andrew D Smith

# Set static for 3rd party libraries -- that aren't header-only

message(STATUS "Enabling static linkage for all non-system libraries")

# required
set(ZLIB_USE_STATIC_LIBS ON)
set(LIBDEFLATE_USE_STATIC_LIBS ON)
set(CURL_USE_STATIC_LIBS ON)
if(NOT USE_MBEDTLS)
  set(OPENSSL_USE_STATIC_LIBS ON)
endif()

# Python3 and nanobind: not relevant here

# optional
set(Curses_USE_STATIC_LIBS ON)  # cmake-lint: disable=C0103

# Set static for the linker so the compiler's libraries will be static
## ADS: using this instead of forcing -static for everything avoids the static
## linkage that Asio warns against, but also means it's not 100% static linked
## ADS: can't do this if the **compiler** is AppleClang because they don't have
## the libc++.a and the libgcc wouldn't make sense anyway.
if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "AppleClang")  # macOS compiler
  list(APPEND GLOBAL_LINKER_OPTIONS -static-libgcc -static-libstdc++)
endif()
