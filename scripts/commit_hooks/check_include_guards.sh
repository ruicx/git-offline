# ===========================================================================
# check_include_guards.sh
# ---------------------------------------------------------------------------
# Check only the supplied
# repository-relative header paths and report all violations in the batch.
# Guards use GIT_OFFLINE_ plus the uppercase path, with punctuation replaced
# by underscores and a final underscore. Public headers use the installed
# include path. Pre-commit invokes this file with Bash 4 or newer.
# ===========================================================================

set -euo pipefail
export LC_ALL=C

violations=0

emit_violation() {
  printf '[ERROR] %s  %s\n' "$1" "$2" >&2
  violations=$((violations + 1))
}

for path in "$@"; do
  path="${path#./}"
  case "$path" in
    third_party/*|build/*) continue ;;
    *.h) ;;
    *) continue ;;
  esac

  if [[ "$path" == include/git_offline/* ]]; then
    guard_path="${path#include/}"
  else
    guard_path="git_offline/$path"
  fi
  guard_path="${guard_path//[^a-zA-Z0-9_]/_}"
  expected="${guard_path^^}_"
  opening_pattern="^[[:space:]]*#[[:space:]]*ifndef[[:space:]]+${expected}[[:space:]]*$"
  define_pattern="^[[:space:]]*#[[:space:]]*define[[:space:]]+${expected}[[:space:]]*$"
  closing_pattern="^[[:space:]]*#[[:space:]]*endif[[:space:]]+//[[:space:]]*${expected}[[:space:]]*$"
  pragma_pattern='^[[:space:]]*#[[:space:]]*pragma[[:space:]]+once([^a-zA-Z0-9_]|$)'
  directive_pattern='^[[:space:]]*#'
  opening_line=""
  define_line=""
  last_line=""
  line_number=0

  while IFS= read -r line || [[ -n "$line" ]]; do
    line_number=$((line_number + 1))
    [[ "$line" =~ ^[[:space:]]*$ ]] && continue
    last_line="$line"
    if [[ "$line" =~ $pragma_pattern ]]; then
      emit_violation "$path:$line_number" 'Use an include guard in place of #pragma once'
    fi
    if [[ -z "$opening_line" ]]; then
      if [[ "$line" =~ $directive_pattern ]]; then
        opening_line="$line"
      fi
    elif [[ -z "$define_line" ]]; then
      define_line="$line"
    fi
  done < "$path"

  if [[ ! "$opening_line" =~ $opening_pattern ]]; then
    emit_violation "$path" "First preprocessor directive must be '#ifndef $expected'"
  fi
  if [[ ! "$define_line" =~ $define_pattern ]]; then
    emit_violation "$path" "Follow the opening guard with '#define $expected'"
  fi
  if [[ ! "$last_line" =~ $closing_pattern ]]; then
    emit_violation "$path" "Finish the header with '#endif  // $expected'"
  fi
done

if ((violations > 0)); then
  printf 'FAILED: %d include-guard violation(s).\n' "$violations" >&2
  exit 1
fi

echo 'OK: include guards clean.'
