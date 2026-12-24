# =============================================================================
# support.cmake
#
# Exercise native Git in disposable directories
# Usage: include("${CMAKE_CURRENT_LIST_DIR}/support.cmake")
# =============================================================================

cmake_minimum_required(VERSION 3.21)
# Keep each run independent of other repositories and user settings
string(RANDOM LENGTH 12 run_id)
set(root "${CMAKE_CURRENT_BINARY_DIR}/offline-${run_id}")
file(MAKE_DIRECTORY "${root}/source" "${root}/test media")
set(ENV{GIT_CONFIG_GLOBAL} "${root}/gitconfig")
set(ENV{GIT_CONFIG_NOSYSTEM} 1)
set(ENV{GIT_TERMINAL_PROMPT} 0)
# Let Git discover both local executables
if(WIN32)
  set(ENV{PATH} "${BIN};$ENV{PATH}")
else()
  set(ENV{PATH} "${BIN}:$ENV{PATH}")
endif()

# Require the expected outcome from each Git command
function(run dir expect)
  execute_process(
    COMMAND "${GIT}" ${ARGN}
    WORKING_DIRECTORY "${root}/${dir}"
    RESULT_VARIABLE result
    OUTPUT_VARIABLE out
    ERROR_VARIABLE err
    OUTPUT_STRIP_TRAILING_WHITESPACE
    TIMEOUT 60
  )
  if(
    (expect AND NOT result STREQUAL "0")
    OR (NOT expect AND (result STREQUAL "0" OR NOT result MATCHES "^[0-9]+$"))
  )
    message(
      FATAL_ERROR
      "[Git fixture] ${ARGN} returned ${result}: ${out} ${err}"
    )
  endif()
  set(output "${out}" PARENT_SCOPE)
  set(errors "${err}" PARENT_SCOPE)
endfunction()
