# =============================================================================
# submodules.cmake
#
# Check recursive offline updates against actual pinned commits
# Usage: ctest --preset dev -R media.submodules
# =============================================================================

cmake_minimum_required(VERSION 3.21)
include("${CMAKE_CURRENT_LIST_DIR}/support.cmake")

# Keep fixture identity and protocol settings local to this CTest run
run(. ON config --global user.name Tester)
run(. ON config --global user.email test@example.org)
run(. ON config --global offline.allowWrite true)
run(. ON offline media init "${root}/test media")
set(url "offline::${root}/test media/team/nested")
foreach(repo IN ITEMS leaf middle source)
  run(. ON init -b main "${repo}")
  file(WRITE "${root}/${repo}/value" "${repo}1")
  run("${repo}" ON add value)
  run("${repo}" ON commit -m initial)
endforeach()

# Publish a plain baseline before introducing the dependencies
run(source ON remote add origin "${root}/source")
run(source ON remote add disc "${url}")
run(source ON push disc main)
run(. ON clone "${url}" reader)
run(middle ON -c protocol.file.allow=always submodule add ../leaf "nested leaf")
run(middle ON commit -am nested)
run(source ON -c protocol.file.allow=always submodule add ../middle module)
run(source ON commit -am parent)
run(source OFF push disc main)
run(source ON ls-remote disc refs/heads/main)
set(advertised "${output}")
run(reader ON rev-parse HEAD)
if(NOT advertised MATCHES "^${output}")
  message(FATAL_ERROR "[submodules] Incomplete dependency advanced main")
endif()

# The leaf worktree advances without a parent commit
run(source ON -c protocol.file.allow=always submodule update --init --recursive)
set(leaf "source/module/nested leaf")
file(WRITE "${root}/${leaf}/value" "leaf2")
run("${leaf}" ON commit -am newer)
run(source ON push disc main)
run(. ON config --global offline.allowWrite false)
run(reader ON remote rename origin disc)
run(reader ON remote add origin https://invalid.invalid/private)
run(reader ON offline pull --rebase disc main)
run(reader ON remote get-url origin)
if(NOT output STREQUAL "https://invalid.invalid/private")
  message(FATAL_ERROR "[submodules] Changed business remote")
endif()
run(. ON offline clone "${url}" "new reader")
foreach(client IN ITEMS reader "new reader")
  file(READ "${root}/${client}/module/nested leaf/value" content)
  run("${client}" ON status --porcelain)
  if(NOT content STREQUAL "leaf1" OR output)
    message(
      FATAL_ERROR
      "[submodules] Expected pinned leaf and clean checkout, got ${content} ${output}"
    )
  endif()
endforeach()

# Publisher updates the pin, then reader retries around a dirty leaf
run(. ON config --global offline.allowWrite true)
run(source/module ON commit -am bump)
run(source ON commit -am bump)
run(source ON offline push disc main --tips-only)
run(. ON config --global offline.allowWrite false)
file(WRITE "${root}/reader/module/nested leaf/value" "local")
run(reader OFF offline pull --rebase disc main)
file(READ "${root}/reader/module/nested leaf/value" content)
if(NOT content STREQUAL "local")
  message(FATAL_ERROR "[submodules] Local edits lost")
endif()
run("reader/module/nested leaf" ON restore value)
run(reader ON offline submodule update)
file(READ "${root}/reader/module/nested leaf/value" content)
if(NOT content STREQUAL "leaf2")
  message(FATAL_ERROR "[submodules] Expected updated pin")
endif()
run(reader ON remote add second "${url}")
run(reader OFF offline submodule update)
run(reader OFF offline submodule update --from origin)
run(reader ON offline submodule update --from disc)

# Detect a damaged dependency independently of the local object database
run(. ON offline media verify "${root}/test media")
file(GLOB_RECURSE pins "${root}/test media/git-offline/pins/*.bundle")
list(LENGTH pins count)
if(NOT count EQUAL 4)
  message(
    FATAL_ERROR
    "[submodules] Expected two baseline pins and two increments"
  )
endif()
set(increments 0)
foreach(pin IN LISTS pins)
  file(STRINGS "${pin}" header LIMIT_COUNT 2)
  list(GET header 1 prerequisite)
  if(prerequisite MATCHES "^-")
    math(EXPR increments "${increments} + 1")
  endif()
endforeach()
if(NOT increments EQUAL 2)
  message(
    FATAL_ERROR
    "[submodules] Expected incremental updates for both dependencies"
  )
endif()
list(GET pins 0 broken)
file(WRITE "${broken}" "damaged")
run(. OFF offline media verify "${root}/test media")
