---
name: cmake-comment-style
description: "Apply the git-offline CMake commenting convention when writing or reviewing CMake files. Use when: writing a new .cmake module; adding flags, options, or variables; reviewing CMake code for comment quality; creating interface targets or toolchain files."
argument-hint: "cmake file or feature to write/review"
---

# git-offline CMake Comment Style

Apply these CMake commenting conventions (aligned with `AGENTS.md` and
[`.gersemirc`](../../../.gersemirc)) whenever writing or reviewing CMake files
in this repository.

---

## When to Use

- Writing or editing any CMake file (`.cmake`, `CMakeLists.txt`, toolchain files)
- Adding or modifying compiler flags, linker options, properties, or cache variables
- Creating `INTERFACE`, `IMPORTED`, or `ALIAS` targets
- Writing `find_package` / `Find<Pkg>.cmake` modules
- Adding platform, compiler, or architecture detection logic
- Writing install rules, CPack configuration, or packaging scripts
- Adding version guards, feature checks, or `try_compile` / `check_*` blocks
- Reviewing existing CMake code for comment quality or consistency
- Onboarding contributors who need to understand the CMake style expected in this repo

---

## Conventions

### 1. File Header Block

Every `.cmake` file opens with a framed block that states its purpose, interface
contract, and usage example.  Use `=` fences for the outer border.

```cmake
# =============================================================================
# <FileName>.cmake
#
# <One-sentence summary of what this module provides.>
# <Additional context if needed — what problem it solves, dependencies, etc.>
#
# Usage:
#   include(cmakes/<FileName>.cmake)
#   <concrete example of the public API>
# =============================================================================
```

Rules:
- Fence width: **77 `=`** characters (matches the 80-column soft limit).
- Filename on the first content line, exactly as it appears on disk.
- Usage block shows the *minimal* invocation a consumer needs.

---

### 2. Section Headers

Divide a file into named logical sections with a full-width `=` fence:

```cmake
# =============================================================================
# Section Title
# =============================================================================
```

Use for top-level groupings: flag blocks, target creation, version guards,
platform checks, install rules, etc.

---

### 3. Sub-section Headers

Use a full-width `-` fence for sub-sections within a major section:

```cmake
# -----------------------------------------------------------------------------
# Sub-section Title
#
# Optional prose describing the sub-section's role or design rationale.
# -----------------------------------------------------------------------------
```

Fence width: **77 `-`** characters.

---

### 4. Per-Item Comments

Every flag, variable, property, or option gets a **dedicated comment block
placed immediately above it** — never to the right as an inline `# …` suffix
(except for very short labels on the same line, like shadow-variable variants).

```cmake
# Warn when a local variable shadows a variable in an outer scope
-Wshadow

# Warn on use of the 'register' storage class specifier, which was
# removed in C++17
-Wregister
```

Rules:
- Start with a **capital letter**, no trailing period.
- Explain **why** the item matters, not just what it is.
- Mention the concrete bug class, ABI risk, or standard violation it catches.
- Keep each comment to **1–3 lines**; use a sub-section header for more.

---

### 5. Conditionally-Added Items

When a flag or block is added only under certain conditions, comment the
condition inline and leave a reminder comment in the base list:

```cmake
# Warn when the indentation of a statement is misleading relative to
# the surrounding control-flow block (the classic "goto fail" bug).
# Available from GCC 6; added conditionally below.
# -Wmisleading-indentation  (added conditionally)
```

Then in the conditional block:

```cmake
# -Wmisleading-indentation was introduced in GCC 6
if(CMAKE_CXX_COMPILER_VERSION VERSION_GREATER_EQUAL "6.0")
  list(APPEND _gcc_flags -Wmisleading-indentation)
endif()
```

---

### 6. Suppression / Whitelist Blocks

Suppression lists must have a structured header that explains the mechanism,
format, and a copy-paste example:

```cmake
# -----------------------------------------------------------------------------
# <Compiler> suppression whitelist
#
# Add <-Wno-xxx / /wdXXXX> entries here to individually silence warnings
# that are enabled by the flags above.
# These flags are appended AFTER the main list, so they always take effect.
#
# Format : -Wno-<warning-name>
# Example: to suppress the "unused-parameter" sub-warning from -Wextra:
#   -Wno-unused-parameter
# -----------------------------------------------------------------------------
set(
  _<compiler>_suppressions
  # -Wno-<warning-name>
)
```

---

### 7. Guard Blocks

Prefer `include_guard(GLOBAL)` for reusable `cmakes/*.cmake` modules. Early-exit
conditions and manual guards must carry a comment:

```cmake
# Guard against multiple inclusions
if(TARGET git_offline_compiler_options)
  return()
endif()
```

---

### 8. `message()` Calls

Status messages from `message(STATUS …)` must include a bracketed **prefix**
that names the responsible target or module:

```cmake
message(STATUS "[git-offline] Applying GCC warning flags")
```

Warning messages must explain the consequence:

```cmake
message(
  WARNING
  "[git-offline] Unknown compiler '${CMAKE_CXX_COMPILER_ID}'. "
  "No warning flags applied."
)
```

---

### 9. Inline Labels (exception to rule 4)

Short discriminating labels (e.g., when a group of similar flags need one-word
identifiers) may appear as trailing `# …` comments on the same line:

```cmake
/w14456  # local variable shadowing a previous local declaration
/w14457  # local variable shadowing a function parameter
```

This is only acceptable when:
- The items are structurally identical (same flag class),
- The per-item difference fits in ≤ 8 words, and
- A preceding block comment has already explained the overall group.

---

### 10. Language

All comments must be written in **English**.  No other languages.

---

## Quick Checklist

Before finishing a CMake file, verify:

- [ ] File header block present with usage example
- [ ] Every logical group has a `===` section header
- [ ] Sub-groups use `---` sub-section headers
- [ ] Every flag / variable / option has a preceding comment explaining *why*
- [ ] Conditional additions are noted in the base list and explained at the
      call site
- [ ] Suppression lists have a structured header with format + example
- [ ] `include_guard(GLOBAL)` present on reusable `cmakes/*.cmake` modules
- [ ] `message()` calls carry a `[target_or_module]` prefix (typically `[git-offline]`)
- [ ] All comments are in English
- [ ] No orphaned `# TODO` or placeholder text left behind
- [ ] Formatted with `gersemi` (2-space indent, 80-column limit, LF line endings)

---
