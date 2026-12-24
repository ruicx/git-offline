# git-offline binary user guide

[中文](user_guide_zh.md)

Install Git on both machines. No source checkout or compiler is needed.
**Readers can skip from section 1 to section 3.** Never initialize the medium
or enable writes on the receiving side.

This prototype publishes fast-forward updates from local `main` in a complete
SHA-1 working repository, including pinned submodules. Practice with a disposable
directory first. The format is experimental. Real discs, power loss and OS-level
write protection have not been validated. Use matching binaries and keep backups.

## 1. Install on both machines

Copy the two programs into one local directory such as `C:\Tools\git-offline\bin`.
`git-offline.exe` handles commands. Git calls `git-remote-offline.exe` automatically
for `offline::` URLs. In PowerShell, check both paths and the command list.

```powershell
$env:Path = "C:\Tools\git-offline\bin;$env:Path"
git --version
Get-Command git-offline, git-remote-offline
git offline -h
```

Repeat the PATH setting in new shells or add the directory to your user PATH
and reopen the terminal. On Linux use executable copies without the .exe
suffix, run `export PATH="/opt/git-offline/bin:$PATH"` and check `git offline -h`.

In `offline::E:/infra/demo`, `E:/` is the existing media root and `infra/demo`
is a logical namespace and repository name. The tool manages physical paths.
For practice replace every `E:/` with a directory such as `D:/transfer/`.
Keep the programs and working repositories outside the medium.

## 2. Writer

Commit changes in your usual shell. In a dedicated writer PowerShell window
use a temporary global Git configuration. This hides other user-level Git
settings in that window. Close it after publishing.

```powershell
$env:GIT_CONFIG_GLOBAL = (New-TemporaryFile).FullName
git config --global offline.allowWrite true
```

Initialize once per new medium. Skip initialization if `git-offline/` already
exists. Add the remote once per project.

```powershell
git offline media init E:/
Set-Location D:/work/demo
git remote add disc offline::E:/infra/demo
```

### Each publication

In a new shell repeat the PATH and temporary writer settings. Check that all
reachable history is cleared for transfer. Uncommitted files, other branch
refs, separate weights and external Git LFS objects are excluded.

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

- Default coverage includes historical submodule pins, even deleted ones.
  Supply missing local objects. If only the published tree needs to work,
  add `--tips-only` to both preview and push. Main history remains available,
  but old dependencies may be missing. Repeat the enhanced push without
  this option after preparing the missing dependencies.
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

**Existing checkout.** Keep the existing Forgejo `origin`. Add `disc` only once.
Check the current branch and preserve local edits before pulling.

```powershell
Set-Location D:/work/demo
git remote -v
git remote add disc offline::E:/infra/demo
git status -sb
git offline pull disc main
```

### Choose one update strategy

The source is `main` on the medium. Integration affects the **current local
branch**. Substitute `origin` for `disc` after a fresh offline clone.

| Situation | Command |
| --- | --- |
| Fast-forward only, stop on divergence | `git offline pull disc main` |
| Replay private commits | `git offline pull --rebase disc main` |
| Merge on a shared branch if your team permits | `git offline pull --no-rebase disc main` |

Check `git status -sb` and `git submodule status --recursive`. A leading space
means a matching pin. Investigate `-` for uninitialized, `+` for a different
commit, and `U` for a conflict. Local HEAD can differ from the published tip
after integration. No changes are automatically pushed to Forgejo.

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
after switching versions manually. Multi-branch publication, standalone
dependency addresses, snapshots and automatic repair remain unsupported.
