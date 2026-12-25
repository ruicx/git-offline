# =============================================================================
# CMakeLists.txt
#
# Share media operations between the CLI and Git transport
# Usage: add_subdirectory(src)
# =============================================================================

add_library(offline_core STATIC git.cc media.cc submodules.cc)
target_link_libraries(offline_core PRIVATE offline_compiler_options)
target_compile_features(offline_core PUBLIC cxx_std_17)
target_include_directories(
  offline_core
  SYSTEM
  PRIVATE "${PROJECT_SOURCE_DIR}/third_party/json/single_include"
)

add_executable(git-offline cli.cc)
target_include_directories(
  git-offline
  SYSTEM
  PRIVATE "${PROJECT_SOURCE_DIR}/third_party/cli11/include"
)
target_link_libraries(git-offline PRIVATE offline_core offline_compiler_options)

add_executable(git-remote-offline helper.cc)
target_link_libraries(
  git-remote-offline
  PRIVATE offline_core offline_compiler_options
)

install(TARGETS git-offline git-remote-offline RUNTIME DESTINATION bin)
