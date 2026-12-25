# git-offline

[Using prebuilt binaries](docs/guides/user_guide.md)

[中文](README_zh.md) · [Requirements](docs/requirements.md) · [Architecture](docs/architecture.md)

This experimental Git transport appends full and incremental bundles to a
directory. Use disposable local directories only. The prototype format is
temporary. Real optical media, interrupted writes and system-level read-only
enforcement have not been validated.

## CI and releases

Pull requests, pushes to main and manual runs check formatting, run Clang
and sanitizer tests, and package Windows x64 and Linux x64/ARM64 binaries.
CI tests the extracted packages, exchanges incremental media between Windows
and each Linux architecture, and rebuilds this repository from an offline clone.
Package artifacts are retained for 14 days.

Use **Actions → CI → Run workflow** for a test build without publication.
Use **Actions → Pre-release → Run workflow** to publish a development build.
Select a branch and run the workflow. After CI passes, GitHub creates a
pre-release tag on the selected commit and attaches the three tested packages
and `SHA256SUMS`. The latest stable release stays unchanged. Repeating the same
version does not overwrite an existing release.

Package versions follow Git history. A commit tagged `v0.1.0` builds as
`0.1.0`. Three commits later the version is `0.1.1.dev3+g1234abcd`, with
the actual short commit hash. A manual pre-release on the tagged commit uses distance zero
(`0.1.1.dev0+g1234abcd`). Before the first release, packages use
`0.1.0.dev<count>+g<hash>`. Only stable `vMAJOR.MINOR.PATCH` tags count.

Pushing a version tag runs the same checks and publishes the tested archives
and `SHA256SUMS` to GitHub Releases. No CMake version edit is needed.

## Build and test

Use CMake 3.21+, a C++17 compiler and Git. Prepare the pinned CLI11 and JSON
submodules before going offline. With access to the configured upstreams use
`git submodule update --init --recursive`. Configuration and compilation use
local files only.

```sh
cmake --preset dev
cmake --build --preset dev
ctest --preset dev
cmake --install build/dev --config RelWithDebInfo --prefix build/install
```

Add `build/install/bin` to PATH so Git can find both executables.

### Compiler diagnostics

Project warnings are errors by default. Set `-DGIT_OFFLINE_WARNINGS_AS_ERRORS=OFF`
to keep warnings without failing the build. All sanitizers default to OFF.
Use separate build directories for ASan and TSan. Linux CI runs these
Clang configurations with the same integration tests as the regular build.

```sh
cmake --preset dev -B build/asan -DCMAKE_BUILD_TYPE=Debug -DGIT_OFFLINE_ENABLE_ASAN=ON -DGIT_OFFLINE_ENABLE_UBSAN=ON
cmake --build build/asan
ctest --test-dir build/asan --output-on-failure

cmake --preset dev -B build/tsan -DCMAKE_BUILD_TYPE=Debug -DGIT_OFFLINE_ENABLE_TSAN=ON
cmake --build build/tsan
ctest --test-dir build/tsan --output-on-failure
```

On MSVC only ASan is supported. Enable `GIT_OFFLINE_ENABLE_ASAN` alone,
build with `--config RelWithDebInfo` and test with `-C RelWithDebInfo`.
Make sure the MSVC ASan runtime DLL is on PATH.

## Publish from the writer

Use a complete SHA-1 working repository with a local `main` branch. Create an
empty directory outside the worktree. The PowerShell example uses a temporary
global configuration in this shell only. Initialize a medium once, then repeat
the push commands after committing changes.

```powershell
$env:GIT_CONFIG_GLOBAL = (New-TemporaryFile).FullName
git config --global offline.allowWrite true
git offline media init D:/scratch
git remote add disc offline::D:/scratch/team/demo
git offline push disc main --dry-run
git offline push disc main
git offline media verify D:/scratch
```

- The default scans changes throughout reachable history, including deleted
  gitlinks. Each dependency needs a complete local object store. If a historical
  dependency is unavailable, the command reports the path and commit.
- To cover only the published tree, use `git offline push disc main --tips-only`.
  This retains the main history but does not promise historical submodule
  checkouts. Later run the enhanced push without the flag to supplement the
  same main commit. Native Git may skip a push when the ref has not changed.
- `--dry-run` prepares bundles on local disk and reports payload bytes.
  Allow additional space for metadata and the filesystem. Set an optional
  limit with `git config --global offline.maxPushSize 100M`. A reviewed
  `--allow-large` overrides only this limit.

## Read from a separate shell

Keep write access disabled. Use an absolute media URL and a local destination.
The last command is for a later publication on a personal branch.

```powershell
git offline media list D:/scratch
git offline media status D:/scratch
git offline clone offline::D:/scratch/team/demo reader
cd reader
git offline pull --rebase origin main
```

For an existing checkout add the `disc` remote from the writer example, then
run `git offline pull --rebase disc main`. Existing `origin` settings are
preserved. Omit the strategy for fast-forward only, or use `--no-rebase`
for a merge. A failed main integration stops before submodule updates.

After a native Git checkout, or to retry after preserving local edits, run
`git offline submodule update --from disc`. Substitute `origin` for a fresh
clone. If exactly one offline remote exists, `--from` is optional. Submodules
are checked out detached at the index pins. Native Git clone and pull alone
do not perform this step. The enhanced commands restrict Git transport to
`offline`. Use trusted local paths and Git configuration.

## Prototype boundaries

The medium stores immutable bundles by pinned commit. `media verify` checks
recorded bundle bytes using Git blob IDs and follows dependency prerequisites.
It does not authenticate publishers or repair damage. Use one writer at a time.
The format is experimental. Use the same version at both ends and a fresh test
medium. There is no standalone dependency namespace yet. Multi-ref updates,
shallow sources, automatic recovery, independent snapshots, and production
read-only enforcement remain outside this prototype.
