# Check package naming in an isolated repository with no network access.
set -euo pipefail
script=$(realpath "$1")
unset GITHUB_REF_TYPE GITHUB_REF_NAME PRERELEASE
d=$(mktemp -d)
trap 'rm -rf -- "$d"' EXIT
cd "$d"
git init -q -b main
git config user.email test@example.org
git config user.name Test
commit() { git commit -qm change --allow-empty; }
check() {
  actual=$(bash "$script")
  echo "$actual"
  [[ $actual == "$1" ]]
}
commit
check "0.1.0.dev1+g$(git rev-parse --short=8 HEAD)"
git tag -a v0.1.0 -m release
check 0.1.0
GITHUB_REF_TYPE=tag GITHUB_REF_NAME=v0.1.0 check 0.1.0
PRERELEASE=true check "0.1.1.dev0+g$(git rev-parse --short=8 HEAD)"
commit
git tag v0.2.0-rc1
commit
commit
dev="0.1.1.dev3+g$(git rev-parse --short=8 HEAD)"
PRERELEASE=true check "$dev"
git tag "v$dev"
check "$dev"
if GITHUB_REF_TYPE=tag GITHUB_REF_NAME=v0.1.0 bash "$script"; then exit 1; fi
if GITHUB_REF_TYPE=tag GITHUB_REF_NAME=v0.2.0-rc1 bash "$script"; then exit 1; fi
git tag v1.2.9
check 1.2.9
commit
check "1.2.10.dev1+g$(git rev-parse --short=8 HEAD)"
