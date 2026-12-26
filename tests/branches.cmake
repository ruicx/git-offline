# =============================================================================
# branches.cmake
#
# Exercise branch selection and shared incremental bundles
# Usage: ctest --preset dev -R media.branches
# =============================================================================

cmake_minimum_required(VERSION 3.21)
include("${CMAKE_CURRENT_LIST_DIR}/support.cmake")

# Keep the source and reader independent of machine configuration
set(disc "${root}/test media")
set(url "offline::${disc}/team/demo")
run(. ON config --global user.name Tester)
run(. ON config --global user.email test@example.org)
run(. ON config --global offline.allowWrite true)
run(. ON offline media init "${disc}")
run(source ON init -b main)
run(source ON remote add disc "${url}")
run(source ON commit --allow-empty -m base)
run(source ON switch -c feature/dev)
run(source ON commit --allow-empty -m dev)
run(source ON tag skipped)
run(source ON update-ref refs/remotes/upstream/private HEAD)
run(source ON offline push disc)
run(source ON ls-remote --refs disc)
# The implicit push must select only the checked-out branch
if(NOT output MATCHES "^[a-f0-9]+[ \t]+refs/heads/feature/dev$")
  message(FATAL_ERROR "[branches] Unexpected initial refs: ${output}")
endif()
run(. ON offline clone "${url}" reader)
run(reader ON symbolic-ref --short HEAD)
if(NOT output STREQUAL "feature/dev")
  message(FATAL_ERROR "[branches] Wrong clone default")
endif()

# Both an ancestor and an alias can be advertised without new objects
run(source ON branch alias)
run(source ON switch --detach)
run(source OFF offline push disc)
run(source OFF offline push disc main --all)
run(source ON offline push disc --all --dry-run)
run(source OFF ls-remote --exit-code disc refs/heads/main)
run(source ON offline push disc main)
run(source ON offline push disc --all)
file(GLOB_RECURSE bundles "${disc}/*.bundle")
list(LENGTH bundles count)
if(NOT count EQUAL 1)
  message(FATAL_ERROR "[branches] Redundant bundle for existing objects")
endif()
run(reader ON fetch origin)
run(reader ON rev-parse --verify origin/main)
run(reader ON rev-parse --verify origin/alias)
run(reader OFF rev-parse --verify origin/private)
run(reader OFF rev-parse --verify refs/tags/skipped)

# Publish divergent tips in a single native Git batch
run(source ON switch main)
run(source ON commit --allow-empty -m new-main)
run(source ON switch feature/dev)
run(source ON commit --allow-empty -m new-dev)
run(source ON push disc --all)
run(. ON clone "${url}" fresh)
run(reader ON fetch origin)
foreach(branch IN ITEMS main feature/dev alias)
  run(source ON rev-parse "${branch}")
  set(expected "${output}")
  foreach(repo IN ITEMS reader fresh)
    run("${repo}" ON rev-parse "origin/${branch}")
    if(NOT output STREQUAL expected)
      message(FATAL_ERROR "[branches] Wrong ${branch} in ${repo}")
    endif()
  endforeach()
endforeach()
run(fresh ON fsck --full)
run(reader ON offline pull origin feature/dev)
run(reader ON rev-parse HEAD)
set(integrated "${output}")
run(source ON rev-parse feature/dev)
if(NOT output STREQUAL integrated)
  message(FATAL_ERROR "[branches] Failed to pull the selected branch")
endif()
# Both tips must share a single incremental object pack
file(GLOB_RECURSE bundles "${disc}/*.bundle")
list(LENGTH bundles count)
if(NOT count EQUAL 2)
  message(FATAL_ERROR "[branches] Expected one shared increment")
endif()
run(. ON offline media verify "${disc}")

# Reject the entire CLI batch if any branch would rewind
run(source ON branch -f alias main)
run(source ON commit --allow-empty -m blocked)
run(source ON ls-remote disc)
set(before "${output}")
run(source OFF offline push disc --all)
run(source ON ls-remote disc)
if(NOT output STREQUAL before)
  message(FATAL_ERROR "[branches] Partial publication")
endif()

# A remote branch cannot become a directory without an explicit deletion
run(source ON branch -D alias)
run(source ON branch alias/child)
run(source OFF offline push disc alias/child)

# Append to an original single-main medium without rewriting its baseline
set(legacy "${disc}/git-offline/repositories/team/legacy/txn-original")
file(MAKE_DIRECTORY "${legacy}/complete")
run(source ON bundle create "${legacy}/data.bundle" refs/heads/main)
run(source ON hash-object --no-filters "${legacy}/data.bundle")
set(digest "${output}")
run(source ON rev-parse main)
file(
  WRITE "${legacy}/published.json"
  "{\"base\":\"\",\"tip\":\"${output}\",\"digest\":\"${digest}\"}"
)
run(source ON remote add legacy "offline::${disc}/team/legacy")
run(source ON offline push legacy --all)
run(. ON clone "offline::${disc}/team/legacy" migrated)
run(migrated ON rev-parse --verify origin/feature/dev)
run(migrated ON fsck --full)
run(. ON offline media verify "${disc}")
