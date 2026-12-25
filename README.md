# git-offline

[中文](README_zh.md) · [Download the latest release](https://github.com/ruicx/git-offline/releases/latest) · [Binary user guide](docs/guides/user_guide.md)

## 1. Overview

**git-offline transfers Git commits in one direction between disconnected machines using removable media.** For example, a framework team can publish `main` from a connected machine while a model team rebases its private branch inside an isolated network. Private commits stay on the receiving machine. Each team can use a regular working repository without running a Git server.

```mermaid
flowchart LR
    W["Writer · main"] -->|Full bundle, then increments| M[("Offline medium")]
    M -->|Read only| V{"Verification passed?"}
    V -->|Yes| R["Clone or update locally"]
    V -->|No| S["Stop and keep the local checkout"]
```

The writer appends Git bundles and reuses submodule data by pinned commit. The medium can return to the writer for another update. The reader never needs to write back.

> **Experimental.** Practice with a disposable local directory first. The format may change. Real optical discs, interrupted writes and system-level write protection have not been validated. Enforce read-only access through the OS or hardware where required.

## 2. Installation and setup

Install Git on both machines (2.33 or newer recommended). Download the **same version** from [GitHub Releases](https://github.com/ruicx/git-offline/releases/latest), choosing the archive for each host. No compiler is needed.

| Host | Archive suffix |
| --- | --- |
| Windows x64 | `windows-x86_64.zip` |
| Linux x64 | `linux-x86_64.tar.gz` |
| Linux ARM64 | `linux-aarch64.tar.gz` |

Linux packages target glibc 2.31 or newer. Check with `uname -m` and `getconf GNU_LIBC_VERSION`.

Extract the archive locally. Keep both programs in `bin` and adjust the path below for the current shell.

**Windows PowerShell**

```powershell
$env:Path = "C:\Tools\git-offline\bin;$env:Path"
Get-Command git-offline, git-remote-offline
git offline -h
```

**Linux**

```sh
export PATH="/opt/git-offline/bin:$PATH"
command -v git-offline git-remote-offline
git offline -h
```

Git discovers both programs automatically. For help, use `git offline -h` or `git-offline --help`. Git handles `git offline --help` by looking for a separate manual page. On Windows this can report a missing `git-offline.html`.

## 3. Offline synchronization

The PowerShell examples use an empty directory outside the repository, `D:/transfer`, as a test medium. The mount path may differ between machines. Keep the project name `infra/demo` the same. Git uses `disc` as a local remote name. You do not need to create an `infra/demo` directory.

### Writer · Initialize and publish

Commit your work in a complete SHA-1 working repository. Check that local `main` and its reachable history may enter the receiving network. Uncommitted changes and external Git LFS objects are excluded.

Enable writes in a dedicated writer shell. Repeat these two commands in each new writer shell. The temporary file hides your usual user-level Git configuration in that shell.

```powershell
$env:GIT_CONFIG_GLOBAL = (New-TemporaryFile).FullName
git config --global offline.allowWrite true
```

Initialize each new medium once. Add `disc` once per working repository.

```powershell
git offline media init D:/transfer
git remote add disc offline::D:/transfer/infra/demo
```

For each publication, preview the payload size locally. Leave room for metadata and filesystem overhead before pushing. Run only one writer at a time.

```powershell
git offline media status D:/transfer
git offline push disc main --dry-run
```

After confirming capacity, write and verify the update.

```powershell
git offline push disc main
git offline media verify D:/transfer
```

Hand over the medium only after verification succeeds. Subsequent pushes append fast-forward updates. Keep the earlier bundles because later increments may depend on them.

### Reader · Verify, then clone or update

**Keep writes disabled and never run `media init` on the reader.** Check the medium on arrival. If verification fails, stop, preserve the local checkout and ask the writer to inspect or recreate the medium.

```powershell
git offline media verify D:/transfer
git offline media list D:/transfer
```

**For a new checkout**, clone with pinned submodules. The offline remote is named `origin`.

```powershell
git offline clone offline::D:/transfer/infra/demo D:/work/demo
Set-Location D:/work/demo
```

For later updates, run `git offline pull origin main` in this checkout.

**For an existing checkout**, keep the current `origin`. In that repository, add `disc` once, check the current branch and save uncommitted work. To replay your private commits on the writer's latest `main`, use the following commands.

```powershell
git remote add disc offline::D:/transfer/infra/demo
git status -sb
git offline pull --rebase disc main
```

Skip `remote add` on later runs. Without a strategy, pull allows only fast-forwards. Use `--no-rebase` to allow a merge. Submodule updates start only after the main repository integrates successfully.

### Submodules and limitations

- Set a per-push limit with `git config --global offline.maxPushSize 100M`. After reviewing the preview, `--allow-large` overrides only this limit for one push.
- The writer checks changes to submodule pins throughout reachable history, including deleted dependencies. Each requires a complete local object store. To cover only the published tree, add `--tips-only` to both preview and push. The main history remains intact. Repeat the default push after restoring missing dependencies.
- After a native Git checkout, run `git offline submodule update --from disc` to check out index pins recursively. Use `origin` for a fresh clone. With one offline remote, you may omit `--from`. Submodules use detached HEADs.
- `media verify` checks bundle contents and prerequisites. It cannot authenticate publishers or repair damage. Use trusted media, paths and Git settings. Shallow sources, multi-branch publication, standalone submodule addresses and independent snapshots are unsupported.

See the [binary user guide](docs/guides/user_guide.md) for size limits, conflict handling and troubleshooting.

## 4. Development

### Source layout and call flow

For `git offline pull disc main`, Git selects the CLI by command name and the remote helper by the `offline::` URL.

```mermaid
sequenceDiagram
    participant C as git-offline
    participant G as Git
    participant H as git-remote-offline
    participant M as Offline medium
    C->>G: Pull and integrate main
    G->>H: List and fetch the published commit
    H->>M: Read records and bundles
    M-->>H: Return bundle data
    H-->>G: Finish importing objects
    G-->>C: Return integration result
    opt Main repository integrated successfully
        C->>G: Update pinned submodules recursively
    end
```

| Area | Source |
| --- | --- |
| Commands, arguments and operation order | [cli.cc](src/cli.cc) |
| Remote helper protocol and Git subprocesses | [helper.cc](src/helper.cc), [git.cc](src/git.cc) |
| Media layout, publishing, fetching and verification | [media.cc](src/media.cc) |
| Submodule discovery and pinned checkouts | [submodules.cc](src/submodules.cc) |

Read the [requirements](docs/requirements.md) and [architecture](docs/architecture.md) first. Cover behavior changes in [tests/](tests/) using disposable repositories and check that readers leave media contents intact.

### Build and test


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

Run `pre-commit run --all-files` before committing. See the [hook guide](docs/guides/pre_commit_hooks.md) for setup.

### CI and releases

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
