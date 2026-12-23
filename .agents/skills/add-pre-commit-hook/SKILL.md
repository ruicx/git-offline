---
name: add-pre-commit-hook
description: Add and test a project-specific local pre-commit check in git-offline. Use when a staged-file rule needs a custom script or hook registration.
---

# Add a local pre-commit hook

1. Check [the configuration](../../../.pre-commit-config.yaml) for an existing
   upstream check. Keep local rules deterministic, fast and offline.
2. Follow [the guard checker](../../../scripts/commit_hooks/check_include_guards.sh).
   Use Bash 4+ for simple checks or standard-library Python for structured input.
   Process only supplied paths, quote paths, and skip build and vendored files.
   Collect all violations with path and reason on stderr. Exit 0 for a clean
   batch, 1 for violations, and 2 for missing prerequisites.
3. Register a stable `git-offline-<name>` id under `repo: local` with
   `language: system`, an explicit interpreter and a `./scripts/commit_hooks/` path.
   Limit matches with `files` or `types_or`. For directly executed scripts add a
   shebang and track the executable bit.
4. Update [AGENTS.md](../../../AGENTS.md) and the
   [English](../../../docs/guides/pre_commit_hooks.md) and
   [Chinese](../../../docs/guides/pre_commit_hooks_zh.md) guides.
5. Run `pre-commit validate-config`, then `pre-commit run <id> --files <paths>`
   on both passing and deliberately failing fixtures in a temporary checkout.
   Verify the reason for failure. Run `pre-commit run --all-files` and report
   skipped checks separately.
