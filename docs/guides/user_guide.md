# git-offline binary user guide

[中文](user_guide_zh.md)

Install Git on both machines. No source checkout or compiler is needed.
**Readers can skip from section 1 to section 3.** Never initialize the medium
or enable writes on the receiving side.

This prototype publishes fast-forward updates from local branches in a complete
SHA-1 working repository, including pinned submodules. Practice with a disposable
directory first. The format is experimental. Real discs, power loss and OS-level
write protection have not been validated. Use matching binaries and keep backups.

## 1. Install on both machines

Choose the archive for each machine. Use the same release on both sides.
We recommend Git 2.33 or newer. On Linux, run `uname -m`,
`getconf GNU_LIBC_VERSION` and `git --version` on the target host.

| Host | Archive suffix |
| --- | --- |
| Windows x64 | `windows-x86_64.zip` |
| Linux x64 | `linux-x86_64.tar.gz` |
| Linux ARM64 (including aarch64 Ascend 910B hosts) | `linux-aarch64.tar.gz` |

Linux packages target glibc 2.31 or newer across distributions.
The C++ and GCC runtimes are linked statically. No NPU driver is required.
Older glibc and musl systems are outside the tested target range.
Verify downloaded archives against the release `SHA256SUMS` file (for example,
`sha256sum -c --ignore-missing SHA256SUMS` on Linux or `Get-FileHash` in
PowerShell), extract locally and use the `bin` directory.

Copy the two programs into one local directory such as `C:\Tools\git-offline\bin`.
`git-offline.exe` handles commands. Git calls `git-remote-offline.exe` automatically
for `offline::` URLs. In PowerShell, check both paths and the command list.

```powershell
$env:Path = "C:\Tools\git-offline\bin;$env:Path"
git --version
Get-Command git-offline, git-remote-offline
git offline -h
```

Confirm both executable paths are shown and that help lists `media`, `clone`,
`submodule`, `push` and `pull`. Repeat the PATH setting in new shells or add
the directory to your user PATH and reopen the terminal. On Linux use
executable copies without the .exe suffix, run
`export PATH="/opt/git-offline/bin:$PATH"` and check `git offline -h`.

In `offline::E:/infra/demo`, `E:/` is the existing media root and `infra/demo`
is a logical namespace and repository name. The tool manages physical paths.
For practice replace every `E:/` with a directory such as `D:/transfer/`.
Keep the programs and working repositories outside the medium.

### How Git finds the two programs

Adding their directory to PATH is enough. No plugin registration or Git alias
is required. Git uses two naming conventions.

- **External subcommand.** For `git offline media list E:/`, Git looks for
  `git-offline.exe` using the `git-<subcommand>` convention and passes the
  remaining arguments through. Running `git-offline.exe media list E:/`
  directly gives the same listing.
- **Remote helper.** If `disc` points to `offline::E:/infra/demo`, running
  `git ls-remote disc` makes Git select `git-remote-offline.exe` from the
  `offline::` prefix. Git invokes `git-remote-offline.exe disc E:/infra/demo`
  and exchanges requests and results over standard input and output. The local
  remote name can also be `origin`. See the [Git remote helper documentation](https://git-scm.com/docs/gitremote-helpers).

One command can use both programs. For `git offline pull disc main`, Git
starts `git-offline.exe`, which calls Git to pull the main repository. Git
starts the helper when it accesses the `offline::` URL. After successful
integration the CLI updates the submodules.

**Optional check.** Connect the medium and run these read-only commands in a
repository with an offline remote. Replace `disc` with `origin` if appropriate.

```powershell
$previousTrace = $env:GIT_TRACE
try {
    $env:GIT_TRACE = "1"
    git offline -h
    git ls-remote disc
} finally {
    $env:GIT_TRACE = $previousTrace
}
```

Look for `exec: git-offline` and `exec: git-remote-offline` in the respective
traces. If help works but Git cannot find the helper, check the result of
`Get-Command git-remote-offline`.

## 2. Writer

Commit changes in your usual shell. In a dedicated writer shell, point global
Git configuration to a temporary file so your usual user-level settings stay
hidden. Close that shell after publishing.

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

Initialize once per new medium. `media init` creates the target directory and
any missing parents. Skip initialization if `git-offline/` already
exists. Add the remote once per project.

```powershell
git offline media init E:/
Set-Location D:/work/demo
git remote add disc offline::E:/infra/demo
```

### Each publication

In a new shell repeat the PATH and temporary writer settings. Check that all
reachable history is cleared for transfer. Uncommitted files, separate weights
and external Git LFS objects are excluded.

- `git offline push disc` publishes the current branch. With detached HEAD, name
  a local branch explicitly, as in `git offline push disc dev`, or use `--all`.
- Preview all local branches with `git offline push disc --all --dry-run`.
  Review temporary branches too. Run `git offline push disc --all` or native
  `git push disc --all` to publish. Tags and remote-tracking refs are excluded.
  Deleting a local branch leaves the published branch intact.
- Selected branches share one incremental bundle and their pinned dependencies.
  Both push commands collect dependencies recursively at each selected tip
  by default. The explicit `--tips-only` option keeps this behavior.
- Upgrade both programs on both machines before writing. New readers accept
  legacy single-branch media. Old readers cannot interpret new publications.

```powershell
git log -1 --oneline main
git offline media status E:/
git offline push disc main --dry-run
```

Preview builds local bundles. Leave room for filesystem overhead and metadata.
Use one writer at a time. After reviewing the estimate, publish and verify.

```powershell
git offline push disc main
git offline media verify E:/
git offline media list E:/
```

Look for `Verified` and check that the listed commit matches `git rev-parse main`.
An unchanged publication reports `Everything up-to-date`. Wait for the system
to finish writing and safely eject any disc. Verify again on the reader.

- The main repository retains full reachable history. Older commits may lack
  dependencies. Shallow submodules retain the available ancestry of each pin
  and its shallow boundaries. Every current pin must still exist locally.
- To cover historical dependencies, including deleted submodules, add
  `--full-history` to preview and push. Supply complete local histories first.
  You can repeat `git offline push disc main --full-history` after deepening
  dependencies even if the branch has not moved. Omit `--tips-only` in this mode.
- Set an optional limit with `git config --global offline.maxPushSize 100M`.
  After review, `--allow-large` overrides only this limit. Write permission
  and available space are still checked.

## 3. Reader

Keep writes disabled. Do not initialize the medium. Enforce mandatory read-only
access through the OS. Check the medium and find the repository name.

```powershell
git offline media verify E:/
git offline media list E:/
```

If verification fails, keep the existing checkout and ask the writer to inspect
or recreate the medium. Verification detects damage but cannot authenticate
the publisher or repair files.

### Choose one setup

**New checkout.** Choose a new or empty destination. The clone restores
nested submodules and names its offline remote `origin`.

```powershell
git offline clone offline::E:/infra/demo D:/work/demo
Set-Location D:/work/demo
git remote -v
```

For later updates use `git offline pull origin main`.

**Existing checkout.** Keep the existing internal `origin` (such as Forgejo or
GitLab). Add `disc` only once. Check the current branch and preserve local
edits before pulling.

```powershell
Set-Location D:/work/demo
git remote -v
git remote add disc offline::E:/infra/demo
git status -sb
git offline pull disc main
```

### Choose one update strategy

Clones check out the first publication's default branch (`main` if present,
otherwise the first branch in Git refname order). Run `git fetch disc` and
`git branch -r` to refresh and list remote-tracking branches without switching.
Use `origin` for a fresh clone. To integrate another source branch, run
`git offline pull disc dev`. Omitting the pull branch still selects `main`.

In the examples below the source is `main` on the medium. Integration affects the **current local
branch**. Substitute `origin` for `disc` after a fresh offline clone.

| Situation | Command |
| --- | --- |
| Fast-forward only, stop on divergence | `git offline pull disc main` |
| Replay private commits | `git offline pull --rebase disc main` |
| Merge on a shared branch if your team permits | `git offline pull --no-rebase disc main` |

Check `git status -sb` and `git submodule status --recursive`. A leading space
means a matching pin. Investigate `-` for uninitialized, `+` for a different
commit, and `U` for a conflict. Local HEAD can differ from the published tip
after integration. No changes are automatically pushed to the internal remote.

## 4. Troubleshooting

| Symptom | Action |
| --- | --- |
| Missing command or helper | Check PATH for both executables. Use `git offline -h`. |
| Drive letter changed | Check `git remote -v` first. Run `git remote set-url disc offline::F:/infra/demo` for the offline remote only. |
| `Read-only mode` | Readers should stay read-only. Writers should check the dedicated shell. |
| Rebase conflict | Check `git status`, resolve and stage changes, then run `git rebase --continue` or cancel with `git rebase --abort`. Update submodules after integration. |
| `Main integrated` or dirty submodule | Preserve edits or restore missing dependencies, then run `git offline submodule update --from disc` without repeating the pull. |
| Multiple offline remotes | Specify `--from disc`. With just one, run `git offline submodule update`. |

Submodules use detached HEAD at the indexed commits. Run the standalone update
after switching versions manually. Standalone
dependency addresses, snapshots and automatic repair remain unsupported.
