# =============================================================================
# CMakeLists.txt
#
# Build the offline Git commands using prepared local dependencies
# Usage: cmake --preset dev
# =============================================================================

cmake_minimum_required(VERSION 3.21)
# Release archives derive their version from Git without requiring Git at configure time
project(git_offline LANGUAGES CXX)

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

# Treat project diagnostics as errors unless the caller opts out
option(GIT_OFFLINE_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" ON)

# Detect invalid memory accesses in development builds
option(GIT_OFFLINE_ENABLE_ASAN "Enable AddressSanitizer" OFF)

# Detect data races in a separate build from ASan
option(GIT_OFFLINE_ENABLE_TSAN "Enable ThreadSanitizer" OFF)

# Preserve the undefined behavior checks used by the Clang CI build
option(GIT_OFFLINE_ENABLE_UBSAN "Enable UndefinedBehaviorSanitizer" OFF)

include(cmakes/utils/CompilerOptions.cmake)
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
  foreach(
    scenario
    IN
    ITEMS roundtrip submodules history recovery branches
  )
    add_test(
      NAME media.${scenario}
      COMMAND
        "${CMAKE_COMMAND}" "-DBIN=$<TARGET_FILE_DIR:git-offline>"
        "-DGIT=${GIT_EXECUTABLE}" -P
        "${PROJECT_SOURCE_DIR}/tests/${scenario}.cmake"
    )
  endforeach()
endif()
