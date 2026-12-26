# =============================================================================
# roundtrip.cmake
#
# Exercise native Git in disposable directories
# Usage: ctest --preset dev -R media.roundtrip
# =============================================================================

cmake_minimum_required(VERSION 3.21)
include("${CMAKE_CURRENT_LIST_DIR}/support.cmake")

# Exercise first publication and repeat pushes
set(url "offline::${root}/test media/team/demo")
run(source ON init -b main)
run(source ON config user.name Tester)
run(source ON config user.email test@example.org)
run(source ON config offline.allowWrite true)
# Reject untrusted write permission before creating any parent directories
run(source OFF offline media init "${root}/new/disc")
if(EXISTS "${root}/new")
  message(FATAL_ERROR "[roundtrip] Read-only init created a directory")
endif()
run(source ON config --global offline.allowWrite true)
# Initialize a missing directory tree exactly once
run(source ON offline media init "${root}/new/disc")
run(source ON offline media list "${root}/new/disc")
run(source OFF offline media init "${root}/new/disc")
run(source ON offline media init "${root}/test media")
file(WRITE "${root}/source/framework.txt" "v1")
run(source ON add framework.txt)
run(source ON commit -m first)
run(source ON rev-parse HEAD)
set(base "${output}")
run(source ON remote add disc "${url}")
run(source ON config --global offline.maxPushSize 1)
run(source OFF push disc main)
run(source ON offline push disc main --allow-large)
run(source ON config --global --unset offline.maxPushSize)
run(source ON push disc main)
file(WRITE "${root}/source/framework.txt" "v2")
run(source ON commit -am second)
run(source ON push --dry-run disc main)
file(GLOB_RECURSE first "${root}/test media/*.bundle")
list(LENGTH first count)
if(NOT count EQUAL 1)
  message(FATAL_ERROR "[roundtrip] Repeat or dry run wrote to media")
endif()

# Clone with read-only permissions and integrate a later increment
run(source ON config --global offline.allowWrite false)
run(. ON clone "${url}" client)
run(client ON config user.name Developer)
run(client ON config user.email dev@example.org)
file(WRITE "${root}/client/model.txt" "local")
run(client ON add model.txt)
run(client ON commit -m business)
run(source OFF push disc main)
run(source ON config --global offline.allowWrite true)
run(source ON push disc main)
run(source ON config --global offline.allowWrite false)
file(GLOB_RECURSE bundles "${root}/test media/*.bundle")
list(LENGTH bundles count)
if(NOT count EQUAL 2)
  message(FATAL_ERROR "[roundtrip] Expected one baseline and one increment")
endif()
list(REMOVE_ITEM bundles ${first})
file(STRINGS "${bundles}" header LIMIT_COUNT 2)
list(GET header 1 prerequisite)
if(NOT prerequisite MATCHES "^-${base}")
  message(FATAL_ERROR "[roundtrip] Missing baseline prerequisite in ${header}")
endif()
run(client ON pull --rebase origin main)
file(READ "${root}/client/model.txt" model)
file(READ "${root}/client/framework.txt" framework)
if(NOT model STREQUAL "local" OR NOT framework STREQUAL "v2")
  message(FATAL_ERROR "[roundtrip] Rebase did not preserve both files")
endif()
run(source ON rev-parse HEAD)
set(expected "${output}")
run(client ON rev-parse HEAD^)
if(NOT output STREQUAL expected)
  message(FATAL_ERROR "[roundtrip] Wrong commit after pull")
endif()
run(. ON clone "${url}" fresh)
run(fresh ON fsck --full)
# Incomplete write attempts are invisible until their completion marker exists
file(
  MAKE_DIRECTORY
    "${root}/test media/git-offline/repositories/team/demo/txn-incomplete"
)
file(
  WRITE
    "${root}/test media/git-offline/repositories/team/demo/txn-incomplete/published.json"
  "{"
)
run(. ON offline media list "${root}/test media")
if(NOT output MATCHES "team/demo ${expected}")
  message(
    FATAL_ERROR
    "[roundtrip] Missing published main after interrupted write"
  )
endif()
run(. ON offline media status "${root}/test media")
run(. ON offline media verify "${root}/test media")

# Exercise incomplete media before allowing remote-tracking updates
run(source ON config --global offline.allowWrite true)
run(source ON commit --allow-empty -m third)
run(source ON push disc main)
run(source ON config --global offline.allowWrite false)
file(GLOB_RECURSE all "${root}/test media/*.bundle")
list(REMOVE_ITEM all ${first} ${bundles})
file(SIZE "${all}" size)
string(REPEAT "x" ${size} damaged)
file(WRITE "${all}" "${damaged}")
run(fresh OFF fetch origin)
run(fresh ON rev-parse origin/main)
if(NOT output STREQUAL expected)
  message(FATAL_ERROR "[roundtrip] Damaged fetch advanced origin/main")
endif()
run(. OFF offline media verify "${root}/test media")
