# =============================================================================
# CompilerOptions.cmake
#
# Apply development compiler settings privately to git-offline targets
#
# Usage:
#   target_link_libraries(my_target PRIVATE offline_compiler_options)
# =============================================================================

include_guard(GLOBAL)

add_library(offline_compiler_options INTERFACE)
include("${CMAKE_CURRENT_LIST_DIR}/CompilerWarnings.cmake")
target_link_libraries(
  offline_compiler_options
  INTERFACE offline_compiler_warnings
)

# Use the same instrumentation in the shared core and both Git commands
if(
  GIT_OFFLINE_ENABLE_ASAN
  OR GIT_OFFLINE_ENABLE_TSAN
  OR GIT_OFFLINE_ENABLE_UBSAN
)
  include("${CMAKE_CURRENT_LIST_DIR}/Sanitizers.cmake")
  target_link_libraries(offline_compiler_options INTERFACE offline_sanitizer)
endif()
