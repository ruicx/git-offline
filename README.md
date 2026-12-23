# git-offline

[中文](README_zh.md) · [Requirements](docs/requirements.md) · [Architecture](docs/architecture.md)

This experimental Git transport appends full and incremental bundles to a
directory. Use disposable local directories only. The prototype format is
temporary. Real optical media, interrupted writes and system-level read-only
enforcement have not been validated.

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

## Try the prototype

Use a complete SHA-1 test repository on `main` without submodule history.
Prepare an empty directory outside the repository. The example isolates the
writer setting in a temporary Git configuration for this PowerShell session.
Use a new shell for the reader.

```powershell
$env:GIT_CONFIG_GLOBAL = New-TemporaryFile | Select-Object -ExpandProperty FullName
git config --global offline.allowWrite true
git offline media init D:/scratch
git remote add disc offline::D:/scratch/team/demo
git push --dry-run disc main
git push disc main
```

In the reader shell, run `git clone offline::D:/scratch/team/demo`.
After another writer commit and push, use `git pull --rebase origin main`
inside the clone. Keep shared branches on their agreed merge policy.

Only `media init` and native Git transport for fast-forward `main` updates
are implemented. The helper checks bundle copies using Git blob IDs.
Multi-branch updates, recursive dependencies, snapshots, repair and
the enhanced offline commands remain planned.
