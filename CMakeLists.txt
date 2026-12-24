# =============================================================================
# CMakeLists.txt
#
# Build the offline Git commands using prepared local dependencies
# Usage: cmake --preset dev
# =============================================================================

cmake_minimum_required(VERSION 3.21)
project(git_offline VERSION 0.1.0 LANGUAGES CXX)

# Fail before compilation if offline preparation is incomplete
foreach(
  header
  IN
  ITEMS
    third_party/cli11/include/CLI/CLI.hpp
    third_party/json/single_include/nlohmann/json.hpp
)
  if(NOT EXISTS "${PROJECT_SOURCE_DIR}/${header}")
    message(
      FATAL_ERROR
      "[git-offline] Missing ${header}. Prepare pinned submodules before configuring."
    )
  endif()
endforeach()

add_subdirectory(src)

# Ship both user guides with the command-line binaries
install(
  FILES docs/guides/user_guide.md docs/guides/user_guide_zh.md
  DESTINATION docs
)

# Exercise the installed Git protocol in an isolated repository
include(CTest)
if(BUILD_TESTING)
  find_package(Git REQUIRED)
  foreach(scenario IN ITEMS roundtrip submodules history recovery)
    add_test(
      NAME media.${scenario}
      COMMAND
        "${CMAKE_COMMAND}" "-DBIN=$<TARGET_FILE_DIR:git-offline>"
        "-DGIT=${GIT_EXECUTABLE}" -P
        "${PROJECT_SOURCE_DIR}/tests/${scenario}.cmake"
    )
  endforeach()
endif()
