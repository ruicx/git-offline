# =============================================================================
# consume.cmake
#
# Test only binaries extracted from the archive on a fresh runner
# Usage: cmake -P scripts/ci/consume.cmake
# =============================================================================

cmake_minimum_required(VERSION 3.21)
# Require exactly one downloadable package for this platform
set(base "${CMAKE_CURRENT_BINARY_DIR}")
file(GLOB archives "${base}/dist/git-offline-*")
list(LENGTH archives count)
if(NOT count EQUAL 1)
  message(FATAL_ERROR "[consume] Expected exactly one release archive")
endif()
file(ARCHIVE_EXTRACT INPUT "${archives}" DESTINATION "${base}/extracted")
file(ARCHIVE_EXTRACT INPUT "${base}/exchange.tar" DESTINATION "${base}")
file(GLOB package "${base}/extracted/git-offline-*")
set(BIN "${package}/bin")
if(WIN32)
  set(suffix ".exe")
else()
  set(suffix "")
endif()
foreach(
  item
  IN
  ITEMS
    "bin/git-offline${suffix}"
    "bin/git-remote-offline${suffix}"
    docs/user_guide.md
    docs/user_guide_zh.md
)
  if(NOT EXISTS "${package}/${item}")
    message(FATAL_ERROR "[consume] Missing ${item}")
  endif()
endforeach()

# Exercise the downloaded installation without the producer's build tree
get_filename_component(source "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
foreach(
  test
  IN
  ITEMS roundtrip history recovery submodules branches
)
  execute_process(
    COMMAND
      "${CMAKE_COMMAND}" "-DBIN=${BIN}" -DGIT=git -P
      "${source}/tests/${test}.cmake"
    COMMAND_ERROR_IS_FATAL ANY
  )
endforeach()

# The writer produced this medium on the opposite operating system
set(GIT git)
set(MEDIA "${base}/exchange")
set(MODE read)
include("${source}/tests/interop.cmake")
