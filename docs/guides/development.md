# git-offline development guide

[中文](development_zh.md)

Read [requirements](../design/requirements.md) and [architecture](../design/architecture.md)
before changing behavior. Cover behavior changes in [tests/](../../tests/)
using disposable repositories and verify that readers leave media contents
intact.

## Build and test

Use CMake 3.21+, a C++17 compiler and Git. Prepare the pinned CLI11 and JSON
submodules before going offline. With access to the configured upstreams, run
`git submodule update --init --recursive`. Configuration and compilation use
local files only.

```sh
cmake --preset dev
cmake --build --preset dev
ctest --preset dev
cmake --install build/dev --config RelWithDebInfo --prefix build/install
```

Add `build/install/bin` to `PATH` so Git can find both executables.

## Compiler diagnostics and sanitizers

Project warnings are errors by default. Set `-DGIT_OFFLINE_WARNINGS_AS_ERRORS=OFF`
to keep warnings without failing the build. All sanitizers default to `OFF`.
Use separate build directories for ASan and TSan. Linux CI runs these Clang
configurations with the same integration tests as the regular build.

```sh
cmake --preset dev -B build/asan -DCMAKE_BUILD_TYPE=Debug -DGIT_OFFLINE_ENABLE_ASAN=ON -DGIT_OFFLINE_ENABLE_UBSAN=ON
cmake --build build/asan
ctest --test-dir build/asan --output-on-failure

cmake --preset dev -B build/tsan -DCMAKE_BUILD_TYPE=Debug -DGIT_OFFLINE_ENABLE_TSAN=ON
cmake --build build/tsan
ctest --test-dir build/tsan --output-on-failure
```

On MSVC only ASan is supported. Enable `GIT_OFFLINE_ENABLE_ASAN` alone, build
with `--config RelWithDebInfo` and test with `-C RelWithDebInfo`. Make sure the
MSVC ASan runtime DLL is on `PATH`.

Run `pre-commit run --all-files` before committing. See the
[pre-commit hook guide](pre_commit_hooks.md) for setup.

## CI and releases

Pull requests, pushes to `main` and manual runs check formatting, run Clang
and sanitizer tests (ASan, UBSan and TSan), and package Windows x64 and Linux
x64/ARM64 binaries. CI tests the extracted packages, exchanges incremental
media between Windows and each Linux architecture, and rebuilds this repository
from an offline clone. Package artifacts are retained for 14 days.

- **Test build only**: run **Actions → CI → Run workflow**.
- **Development pre-release**: run **Actions → Pre-release → Run workflow** on
  the target branch. After CI passes, GitHub creates a pre-release tag on the
  selected commit and attaches the three tested packages and `SHA256SUMS`. The
  latest stable release stays unchanged, and repeating the same version does
  not overwrite an existing release.
- **Stable release**: push a `vMAJOR.MINOR.PATCH` tag. CI runs the same checks
  and publishes the tested archives and `SHA256SUMS` to GitHub Releases. No
  CMake version edit is needed.

### Version derivation

Package versions follow Git history and count only stable `vMAJOR.MINOR.PATCH`
tags:

- A commit tagged `v0.1.0` builds as `0.1.0`.
- Three commits after `v0.1.0`, the version is `0.1.1.dev3+g1234abcd` (with the
  actual short commit hash).
- A manual pre-release on a tagged commit uses distance zero
  (`0.1.1.dev0+g1234abcd`).
- Before the first stable tag, packages use `0.1.0.dev<count>+g<hash>`.
