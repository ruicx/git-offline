# =============================================================================
# package.cmake
#
# Archive the installed binaries and write a medium for another runner
# Usage: cmake -DTARGET_NAME=linux-x86_64 -P scripts/ci/package.cmake
# =============================================================================

cmake_minimum_required(VERSION 3.21)
# Use the project version for both tag validation and archive naming
get_filename_component(source "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
file(
  STRINGS "${source}/CMakeLists.txt"
  project_line
  REGEX "^project\\(git_offline VERSION"
)
if(NOT project_line MATCHES "VERSION ([0-9]+\\.[0-9]+\\.[0-9]+)")
  message(FATAL_ERROR "[package] Cannot determine the git-offline version")
endif()
set(version "${CMAKE_MATCH_1}")
if(
  "$ENV{GITHUB_REF_TYPE}" STREQUAL "tag"
  AND NOT "$ENV{GITHUB_REF_NAME}" STREQUAL "v${version}"
)
  message(FATAL_ERROR "[package] Expected release tag v${version}")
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
