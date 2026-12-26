# git-offline

[中文](README_zh.md) · [Download latest release](https://github.com/ruicx/git-offline/releases/latest) · [Binary user guide](docs/guides/user_guide.md) · [Development guide](docs/guides/development.md)

## Overview

**git-offline transfers Git commits in one direction between disconnected machines using removable media.** For example, a framework team can publish `main` from a connected machine while a model team rebases its private branch inside an isolated network.

```mermaid
flowchart LR
    W["Writer · main"] -->|Full bundle, then increments| M[("Offline medium")]
    M -->|Read only| V{"Verification passed?"}
    V -->|Yes| R["Clone or update locally"]
    V -->|No| S["Stop and keep the local checkout"]
```

- **Strict one-way read-only import**: readers never write back to the medium, keeping private commits and existing internal remotes intact.
- **Incremental & submodule-aware**: appends Git bundles and reuses nested submodule history by pinned commit across updates.
- **Native Git workflow, no server**: works directly with regular working repositories via `git offline` and `offline::` URLs.
- **Prebuilt cross-platform binaries**: ships ready-to-run packages for Windows x64, Linux x64 and Linux ARM64 with no compiler needed.

> **Experimental.** Practice with a disposable local directory first. The media format may change. Real optical discs, interrupted writes and OS-level write protection have not been validated; enforce read-only access via the OS or hardware where required.

## Install

Install Git on both machines (2.33 or newer recommended). Download the **same version** for each host from [GitHub Releases](https://github.com/ruicx/git-offline/releases/latest).

| Host | Archive suffix |
| --- | --- |
| Windows x64 | `windows-x86_64.zip` |
| Linux x64 | `linux-x86_64.tar.gz` |
| Linux ARM64 | `linux-aarch64.tar.gz` |

Linux packages target glibc 2.31 or newer (`uname -m` and `getconf GNU_LIBC_VERSION`). Extract the archive locally, keep both executables in `bin`, and add `bin` to `PATH`:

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

Use `git offline -h` or `git-offline --help` for help (Git treats `git offline --help` as a manual-page lookup).

## Quick start

The examples below use an empty directory outside the repository (`D:/transfer` on Windows, or e.g. `/mnt/transfer` on Linux) as a test medium. Mount paths may differ between machines; keep the logical project name `infra/demo` the same.

### Writer · Initialize and publish

Commit your work in a complete SHA-1 working repository first. Enable writes in a dedicated writer shell (using a temporary config file so your usual user-level Git config stays hidden in that shell):

**Windows PowerShell**

```powershell
$env:GIT_CONFIG_GLOBAL = (New-TemporaryFile).FullName
git config --global offline.allowWrite true
```

**Linux**

```sh
export GIT_CONFIG_GLOBAL="$(mktemp)"
git config --global offline.allowWrite true
```

Initialize each new medium once. `media init` creates the target directory and
any missing parents. Add the `disc` remote once per repository.

```sh
git offline media init D:/transfer
git remote add disc offline::D:/transfer/infra/demo
```

Use `git offline push disc` for the current branch or `git offline push disc dev` for a named branch. To publish all local branches, preview with `git offline push disc --all --dry-run`, then run `git offline push disc --all`. This excludes tags and remote-tracking refs. Upgrade both executables on both machines before publishing to an older medium.

For each publication, check capacity and preview the payload locally, then push and verify before handing over the medium (run only one writer at a time):

```sh
git offline media status D:/transfer
git offline push disc main --dry-run
git offline push disc main
git offline media verify D:/transfer
```

Subsequent pushes append fast-forward increments. Keep earlier bundles on the medium because later increments may depend on them.

### Reader · Verify, then clone or update

**Keep writes disabled and never run `media init` on the reader.** Verify the medium on arrival; if verification fails, stop and keep the local checkout.

```sh
git offline media verify D:/transfer
git offline media list D:/transfer
```

- **New checkout** (clones with pinned submodules; sets offline remote as `origin`):

  ```sh
  git offline clone offline::D:/transfer/infra/demo D:/work/demo
  cd D:/work/demo
  # On later updates: git offline pull origin main
  ```

- **Existing checkout** (keeps existing `origin`; replays private commits onto writer's `main`):

  ```sh
  git remote add disc offline::D:/transfer/infra/demo   # once per repository
  git status -sb
  git offline pull --rebase disc main
  ```

Omit `--rebase` for fast-forward only, or use `--no-rebase` to allow a merge. Submodules update only after the main repository integrates cleanly.

See the [binary user guide](docs/guides/user_guide.md) for `SHA256SUMS` verification, `offline.maxPushSize` / `--allow-large`, `--full-history`, standalone `submodule update`, conflict handling and troubleshooting.

## Limitations

- Supports branch creation and fast-forward updates. Tags, branch deletion, standalone submodule URLs and independent snapshots remain unsupported.
- The main SHA-1 repository must be complete. Both push commands include its full reachable history and recursively collect submodules at branch tips by default. Shallow submodules retain their available history and boundaries.
- Use `git offline push disc main --full-history` for historical dependencies. This requires complete dependency histories. Uncommitted changes and external Git LFS objects are excluded.
- `media verify` checks bundle integrity and prerequisites, but does not authenticate publishers or repair damage.
- Submodules check out as detached HEADs at indexed commits.

## Development

For `git offline pull disc main`, Git dispatches the CLI by command name and the remote helper by the `offline::` URL:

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

Prepare pinned submodules (`git submodule update --init --recursive`), then build and test offline with CMake 3.21+ and a C++17 compiler:

```sh
cmake --preset dev
cmake --build --preset dev
ctest --preset dev
cmake --install build/dev --config RelWithDebInfo --prefix build/install
```

See the [requirements](docs/design/requirements.md), [architecture](docs/design/architecture.md), [development guide](docs/guides/development.md) (sanitizers, CI and release workflows) and [pre-commit hook guide](docs/guides/pre_commit_hooks.md) for full contributor details.
