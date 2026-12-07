# SPDX-License-Identifier: MIT; Copyright 2026 Andrew D Smith

message(STATUS "Configuring data files for cli builds")
if(NOT DEFINED CMAKE_INSTALL_DATADIR)
  message(FATAL_ERROR
    "CMAKE_INSTALL_DATADIR is needed for data configuration but is not defined"
  )
endif()

## DATADIR is used within the sources, taken from config.h where it is
## assigned during the build config
set(DATADIR "${CMAKE_INSTALL_DATADIR}")

# Configure this dir and JSON file for any build. They are always
# needed in the right place with the version in the filename
set(BUILD_DATA_DIR "${PROJECT_BINARY_DIR}/${DATADIR}/transferase")
file(MAKE_DIRECTORY ${BUILD_DATA_DIR})
configure_file(${PROJECT_SOURCE_DIR}/data/transferase_data.json
  ${BUILD_DATA_DIR}/transferase_data_${PROJECT_VERSION}.json
  COPYONLY
)

configure_file(config.h.in config.h)

# Configure full license with all dependencies
file(READ ${PROJECT_SOURCE_DIR}/data/LICENSE LICENSE_TEXT)
configure_file(${PROJECT_SOURCE_DIR}/data/LICENSES.inc.in license.h @ONLY)
