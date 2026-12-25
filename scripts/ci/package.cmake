# =============================================================================
# package.cmake
#
# Archive the installed binaries and write a medium for another runner
# Usage: Set PACKAGE_VERSION in the environment, then run
#   cmake -DTARGET_NAME=linux-x86_64 -P scripts/ci/package.cmake
# =============================================================================

cmake_minimum_required(VERSION 3.21)
# Use one validated version for every platform in this workflow
get_filename_component(source "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
set(version "$ENV{PACKAGE_VERSION}")
if(NOT version MATCHES "^[0-9]+[.][0-9]+[.][0-9]+([.]dev[0-9]+[+]g[0-9a-f]+)?$")
  message(FATAL_ERROR "[package] Invalid or missing PACKAGE_VERSION")
endif()

# Place both binaries and both guides under one versioned directory
set(base "${CMAKE_CURRENT_BINARY_DIR}")
set(name "git-offline-${version}-${TARGET_NAME}")
file(MAKE_DIRECTORY "${base}/dist")
file(RENAME "${base}/stage" "${base}/${name}")
if(WIN32)
  set(options cf "dist/${name}.zip" --format=zip)
else()
  set(options czf "dist/${name}.tar.gz")
endif()
execute_process(
  COMMAND "${CMAKE_COMMAND}" -E tar ${options} "${name}"
  COMMAND_ERROR_IS_FATAL ANY
)

# Preserve empty completion directories across artifact uploads
set(BIN "${base}/${name}/bin")
set(GIT git)
set(MEDIA "${base}/exchange")
set(MODE write)
include("${source}/tests/interop.cmake")
execute_process(
  COMMAND "${CMAKE_COMMAND}" -E tar cf exchange.tar exchange
  COMMAND_ERROR_IS_FATAL ANY
)
