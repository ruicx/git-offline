# Build inside the baseline container with a read-only checkout and no network.
set -euo pipefail

arch="${1:?expected x86_64 or aarch64}"
case "$arch" in
  x86_64) machine='Advanced Micro Devices X86-64' ;;
  aarch64) machine='AArch64' ;;
  *) echo "Unknown architecture: $arch" >&2; exit 1 ;;
esac

export LC_ALL=C
cmake -S /src -B /tmp/build -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF \
  -DCMAKE_EXE_LINKER_FLAGS="-static-libstdc++ -static-libgcc"
cmake --build /tmp/build --parallel 3
cmake --install /tmp/build --prefix /out --strip

for program in /out/bin/git-offline /out/bin/git-remote-offline; do
  readelf -h "$program" | grep -F "Machine:" | grep -F "$machine"
  needed=$(readelf -d "$program" | grep NEEDED)
  echo "$needed"
  if grep -Eq 'libstdc\+\+|libgcc_s' <<< "$needed"; then
    echo "Unexpected shared compiler runtime in $program" >&2
    exit 1
  fi
  versions=$(readelf --version-info "$program" | grep -oE 'GLIBC_[0-9]+(\.[0-9]+)+' | sort -Vu)
  highest=$(tail -n 1 <<< "$versions")
  echo "$program requires up to $highest"
  if [[ $(printf '%s\n' "$highest" GLIBC_2.31 | sort -V | tail -n 1) != GLIBC_2.31 ]]; then
    exit 1
  fi
done
