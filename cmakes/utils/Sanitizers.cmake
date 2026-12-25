# =============================================================================
# Sanitizers.cmake
#
# Verify and apply the requested sanitizer for the target toolchain
#
# Usage:
#   include(cmakes/utils/Sanitizers.cmake)
#   target_link_libraries(my_target PRIVATE offline_sanitizer)
# =============================================================================

include_guard(GLOBAL)

include(CheckCXXSourceCompiles)

# ASan and TSan require incompatible runtimes in the same process
if(GIT_OFFLINE_ENABLE_ASAN AND GIT_OFFLINE_ENABLE_TSAN)
  message(
    FATAL_ERROR
    "[git-offline] Enable ASan and TSan in separate build directories"
  )
endif()

# Force references to the requested runtimes even if a compiler ignores flags
set(offline_sanitizer_probe "")
set(offline_sanitizers "")
if(GIT_OFFLINE_ENABLE_TSAN)
  list(APPEND offline_sanitizers thread)
  string(
    APPEND offline_sanitizer_probe
    [[
    extern "C" void __tsan_init();
    void check_thread() { __tsan_init(); }
  ]]
  )
elseif(GIT_OFFLINE_ENABLE_ASAN)
  list(APPEND offline_sanitizers address)
  string(
    APPEND offline_sanitizer_probe
    [[
    extern "C" int __asan_address_is_poisoned(const void *);
    int check_address(int x) { return __asan_address_is_poisoned(&x); }
  ]]
  )
endif()
if(GIT_OFFLINE_ENABLE_UBSAN)
  if(MSVC)
    message(FATAL_ERROR "[git-offline] UBSan requires GCC or Clang")
  endif()
  list(APPEND offline_sanitizers undefined)
  string(
    APPEND offline_sanitizer_probe
    "int check_overflow(int x) { return x + 1; }"
  )
endif()
string(APPEND offline_sanitizer_probe "int main() { return 0; }")
list(JOIN offline_sanitizers "," offline_sanitizer_kind)

if(MSVC)
  if(GIT_OFFLINE_ENABLE_TSAN)
    message(
      FATAL_ERROR
      "[git-offline] TSan requires a toolchain with -fsanitize=thread support"
    )
  endif()
  # MSVC Debug runtime checks conflict with ASan on older toolsets
  string(
    REGEX REPLACE "(^| )[-/]RTC[1su]+( |$)"
    " "
    offline_asan_debug_flags
    "${CMAKE_CXX_FLAGS_DEBUG}"
  )
  # Report removed flags only when the toolchain supplied runtime checks
  if(NOT "${offline_asan_debug_flags}" STREQUAL "${CMAKE_CXX_FLAGS_DEBUG}")
    message(
      STATUS
      "[git-offline] Removing /RTC flags from CMAKE_CXX_FLAGS_DEBUG for MSVC ASan"
    )
  endif()
  set(CMAKE_CXX_FLAGS_DEBUG "${offline_asan_debug_flags}")
  # Newer CMake versions select runtime checks separately from compiler flags
  if(CMAKE_MSVC_RUNTIME_CHECKS)
    message(
      STATUS
      "[git-offline] CMAKE_MSVC_RUNTIME_CHECKS: ${CMAKE_MSVC_RUNTIME_CHECKS} -> disabled (MSVC ASan)"
    )
  endif()
  set(CMAKE_MSVC_RUNTIME_CHECKS "")
  set(offline_sanitizer_compile /fsanitize=address /Zi)
  # The compiler supplies the runtime library directives to the linker
  set(offline_sanitizer_link /INCREMENTAL:NO /DEBUG)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang|AppleClang)$")
  # Preserve frames and source locations for reports from optimized code
  set(
    offline_sanitizer_compile
    "-fsanitize=${offline_sanitizer_kind}"
    -fno-omit-frame-pointer
    -g
  )
  set(offline_sanitizer_link "-fsanitize=${offline_sanitizer_kind}")
else()
  message(
    FATAL_ERROR
    "[git-offline] ${offline_sanitizer_kind} sanitizer is unavailable for ${CMAKE_CXX_COMPILER_ID}"
  )
endif()

# Link the target runtime even when a cross toolchain normally probes archives
function(offline_check_sanitizer)
  set(CMAKE_TRY_COMPILE_TARGET_TYPE EXECUTABLE)
  string(JOIN " " flags ${offline_sanitizer_compile})
  string(APPEND CMAKE_REQUIRED_FLAGS " ${flags}")
  list(APPEND CMAKE_REQUIRED_LINK_OPTIONS ${offline_sanitizer_link})
  # Keep the probe results independent when reconfiguring a build tree
  string(
    MAKE_C_IDENTIFIER "GIT_OFFLINE_${offline_sanitizer_kind}_SANITIZER_LINKS"
    result
  )
  check_cxx_source_compiles("${offline_sanitizer_probe}" ${result})
  if(NOT ${result})
    message(
      FATAL_ERROR
      "[git-offline] ${offline_sanitizer_kind} sanitizer needs a linkable runtime for ${CMAKE_SYSTEM_PROCESSOR}"
    )
  endif()
endfunction()

offline_check_sanitizer()
add_library(offline_sanitizer INTERFACE)
target_compile_options(offline_sanitizer INTERFACE ${offline_sanitizer_compile})
target_link_options(offline_sanitizer INTERFACE ${offline_sanitizer_link})
