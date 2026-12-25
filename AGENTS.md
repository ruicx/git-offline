# git-offline repository guidelines

Read [requirements](docs/design/requirements.md) for accepted behavior and
[architecture](docs/design/architecture.md) for proposed implementation choices.
Keep the distinction explicit when updating either document.

## Project boundaries

- Share C++17 logic between `git-offline` and `git-remote-offline` under `git_offline`.
  Keep CLI parsing and the Git remote helper protocol in separate entry points.
- Use Git CLI for repository operations. Pass arguments without shell interpolation.
  Reserve helper stdout for protocol messages. Send diagnostics to stderr in English.
- Default to read-only media access. Never place temporary files, locks or logs on
  the medium. Enforce the same checks in both programs and their subprocesses.
- Append new publications only after dependency verification. Preserve original
  commit IDs, tracked `.gitmodules`, existing remotes and local edits.
- Keep machine settings in ignored `CMakeUserPresets.json`. Use pinned submodules
  under `third_party/` and local tools. Never download dependencies during builds.

## Build and testing

- Use CMake 3.21+ for the version 3 presets `dev` (RelWithDebInfo) or `release` (Release). Keep target
  definitions with their owning modules and reusable helpers in `cmakes/`.
- Once build targets exist, run `cmake --preset dev`, `cmake --build --preset dev`
  and `ctest --preset dev`. Test Windows and Linux separately.
- Keep integration tests in `tests/*.cmake` using disposable Git repositories.
  When adding C++ unit tests, use GoogleTest files named `<component>_test.cc`
  and suites named `<Component>Test`, grouped by module.
  Keep real optical media measurements separate from directory simulations.

## Coding style

Follow Google C++ style and [.clang-format](.clang-format). Use two spaces,
`snake_case` for variables, namespaces and files, PascalCase for types and
functions, and `.h` and `.cc` extensions. Use path-derived header guards.
Use English code comments. Maintain English and Chinese user guides.

### CMake

- Start each `CMakeLists.txt` and `.cmake` module with a comment block containing its filename, purpose, and a minimal usage example. Use fences of 77 `=` characters for file headers and major sections, and 77 `-` characters for subsections.
- Place short English comments immediately above options, variables, flags, properties, and guards. Start with a capital letter, omit the trailing period, and explain the requirement or rationale.
- Use lowercase command names and two-space indentation. Keep simple calls on one line. In multiline calls, group arguments by keyword, indent entries under `PUBLIC`, `PRIVATE`, and `INTERFACE`, and put the closing parenthesis on its own line.
- Prefer target-scoped include directories, compile options, and link dependencies. Use visibility keywords to distinguish usage requirements from implementation dependencies.
- Prefix explicit configuration diagnostics with `[target_or_module]` and explain the requirement or consequence.
- Preserve target names, option defaults, dependency scopes, and install layout in style-only changes.

## Comments and Docstrings

Use English comments. Keep the project requirements and architecture in Chinese.

- Use Doxygen `/** … */` blocks for C++ `.h` and `.cc` files (`@file` and `@brief`), types, and functions. In headers, document parameters, return values, preconditions, ownership, lifetime, thread safety, and errors as applicable. Use `@note` or `@warning` for caveats. In `.cc` files, prefer a one-line `/** @brief … */` explaining implementation intent. Keep interface tags in headers.
- Align short member comments as trailing `///<` comments. Place longer `///` blocks above members and use `/** … */` when they need Doxygen tags. Use `// ===` dividers for top-level sections and `// ---` dividers for groups within a class.
- Use NumPy-style docstrings for Python modules, classes, functions, and methods. Include `Parameters`, `Returns`, `Raises`, and `Notes` as applicable.

## Pre-commit hooks

Run `pre-commit run --all-files` before submitting changes.
`git-offline-include-guards` checks path-derived header guards.
See the [hook guide](docs/guides/pre_commit_hooks.md).
When editing CMake files follow [cmake-comment-style](.agents/skills/cmake-comment-style/SKILL.md).
For custom checks use [add-pre-commit-hook](.agents/skills/add-pre-commit-hook/SKILL.md).

## Commits

Use `Feat: <summary>`, `BugFix: <summary>`, `Refactor: <summary>` or
`Doc: <summary>`. Follow the subject with a blank line and a numbered list of changes.
