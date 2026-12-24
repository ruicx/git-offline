# =============================================================================
# recovery.cmake
#
# Confirm a complete local baseline can bypass a damaged earlier bundle
# Usage: ctest --preset dev -R media.recovery
# =============================================================================

cmake_minimum_required(VERSION 3.21)
include("${CMAKE_CURRENT_LIST_DIR}/support.cmake")

# Create two publications separated by a successful clone
set(disc "${root}/test media")
set(url "offline::${disc}/team/recovery")
run(source ON init -b main)
run(source ON config user.name Tester)
run(source ON config user.email test@example.org)
run(. ON config --global offline.allowWrite true)
run(. ON offline media init "${disc}")
run(source ON remote add disc "${url}")
run(source ON commit --allow-empty -m baseline)
run(source ON push disc main)
run(. ON offline clone "${url}" existing)
file(GLOB_RECURSE baseline "${disc}/*.bundle")
run(source ON commit --allow-empty -m increment)
run(source ON push disc main)
run(source ON rev-parse HEAD)
set(tip "${output}")

# Damage the disposable medium after publication
file(WRITE "${baseline}" "lost")
run(. ON config --global offline.allowWrite false)
file(GLOB_RECURSE paths LIST_DIRECTORIES true RELATIVE "${disc}" "${disc}/*")
foreach(path IN LISTS paths)
  if(NOT IS_DIRECTORY "${disc}/${path}")
    file(SHA256 "${disc}/${path}" "before_${path}")
  endif()
endforeach()
run(. OFF offline media verify "${disc}")
run(. OFF offline clone "${url}" empty)
run(. OFF offline clone "${url}" "${disc}/invalid")
run(existing ON offline pull origin main)
run(existing ON rev-parse HEAD)
if(NOT output STREQUAL tip)
  message(FATAL_ERROR "[recovery] Local baseline was not reused")
endif()
run(existing ON fsck --full)
run(source ON commit --allow-empty -m blocked)
run(source OFF offline push disc main --allow-large)

# Compare both directory entries and bytes after successful and failed reads
file(GLOB_RECURSE after LIST_DIRECTORIES true RELATIVE "${disc}" "${disc}/*")
if(NOT paths STREQUAL after)
  message(FATAL_ERROR "[recovery] Media paths changed")
endif()
foreach(path IN LISTS paths)
  if(NOT IS_DIRECTORY "${disc}/${path}")
    file(SHA256 "${disc}/${path}" digest)
    if(NOT digest STREQUAL "${before_${path}}")
      message(FATAL_ERROR "[recovery] Media file changed: ${path}")
    endif()
  endif()
endforeach()
