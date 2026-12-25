# Resolve package names from a complete checkout without a Python dependency.
set -euo pipefail

if [[ $(git rev-parse --is-shallow-repository) == true ]]; then
  echo "Package version requires full Git history" >&2
  exit 1
fi

release='^v(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)$'
if [[ ${GITHUB_REF_TYPE:-} == tag && ${PRERELEASE:-false} != true ]]; then
  tag=${GITHUB_REF_NAME:?}
  if [[ ! $tag =~ $release || $(git rev-parse "refs/tags/$tag^{commit}") != "$(git rev-parse HEAD)" ]]; then
    echo "Expected a vMAJOR.MINOR.PATCH tag on HEAD" >&2
    exit 1
  fi
  echo "${tag#v}"
  exit 0
fi

matches=()
tags=$(git tag --merged HEAD)
while read -r tag; do
  if [[ $tag =~ $release ]]; then
    matches+=(--match "$tag")
  fi
done <<< "$tags"

if (( ${#matches[@]} )); then
  tag=$(git describe --tags --abbrev=0 "${matches[@]}")
  distance=$(git rev-list --count "refs/tags/$tag..HEAD")
  if (( distance == 0 )) && [[ ${PRERELEASE:-false} != true ]]; then
    echo "${tag#v}"
    exit 0
  fi
  IFS=. read -r major minor patch <<< "${tag#v}"
  next="$major.$minor.$((patch + 1))"
else
  next=0.1.0
  distance=$(git rev-list --count HEAD)
fi

echo "$next.dev${distance}+g$(git rev-parse --short=8 HEAD)"
