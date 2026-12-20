#!/usr/bin/env bash
# Build an assertions-enabled clang from the exact sources of NDK r15c's compiler (docs/toolchain.md#the-compilers-
# source), so `-mllvm -debug-only=<pass>` traces (regalloc, isel, jump-threading, machine-sink...) work:
# tools/cc-debug.sh compiles with it. Its code matches clang.exe's on every unit (docs/toolchain.md#a-debug-build-of-
# the-compiler). It also builds LLVM's opt and llc from the same sources: tools/cc.sh --arch arm64 --ir compiles IR
# with them (clang -x ir can't take -ffp-contract=fast; docs/decompiling.md#5-working-from-the-ir). Rerun it on an
# existing build to add them (and the AArch64 target to a build made before it had one).
#
#   tools/build-debug-clang.sh [LLVM_CLONE CLANG_CLONE]
#
# Without arguments it downloads the two pinned commits as tarballs from android.googlesource.com (~50 MB) and checks
# each extracted tree against the commit's git tree hash (gitiles' tarballs aren't byte-stable, so there's no sha256 to
# pin; the tree hash covers every file's content and mode). With clones of platform/external/llvm and .../clang it
# exports the commits from them instead (`git archive`; the clones aren't touched). Writes the sources to
# build/clang-r15c-src and the build to build/clang-r15c-build (~5 minutes at -j16; JOBS=N to change). Run it in the
# dev shell (cmake, ninja, gcc). Building runs LLVM's own CMake scripts: the one exception to CLAUDE.md's rule against
# running downloaded build scripts, for these two tree-hash-verified commits only (user decision, 2026-10-31).
set -euo pipefail

LLVM_COMMIT=40629e6d4dbbaa22cf42174790b45a8075ed3971 LLVM_TREE=85a4e2a193d5a282edf4fdd61639eb9ceb74768a
CLANG_COMMIT=d3aef9bb1abef05fe425b86e8023214d39fe6acd CLANG_TREE=bf71c15c39df1aa4a3344b1700f9ea4fc7af0a85

[[ $# == 0 || $# == 2 ]] || { sed -n '2,16p' "$0" >&2; exit 2; }
root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
src=$root/build/clang-r15c-src out=$root/build/clang-r15c-build

# fetch NAME COMMIT TREE [CLONE]: the commit's files into $src/NAME, verified against its tree hash
fetch() {
  local dir=$src/$1 tmp
  rm -rf "$dir" && mkdir -p "$dir"
  if [[ -n ${4:-} ]]; then
    git -C "$4" archive "$2" | tar -x -C "$dir"
  else
    curl -fsSL "https://android.googlesource.com/platform/external/$1/+archive/$2.tar.gz" | tar -xz -C "$dir"
  fi
  tmp=$(mktemp -d)
  local got
  got=$(cd "$dir" && GIT_DIR=$tmp git -c init.defaultBranch=x init -q && GIT_DIR=$tmp GIT_WORK_TREE=. \
        git -c core.autocrlf=false add -A -f && GIT_DIR=$tmp git write-tree)
  rm -rf "$tmp"
  [[ $got == "$3" ]] || { echo "build-debug-clang.sh: $1's tree is $got, not $3" >&2; rm -rf "$dir"; exit 1; }
}

if [[ ! -f $src/llvm/CMakeLists.txt ]]; then
  fetch llvm "$LLVM_COMMIT" "$LLVM_TREE" "${1:-}"
  fetch clang "$CLANG_COMMIT" "$CLANG_TREE" "${2:-}"
  # the only source edit: CMake 4 refuses OLD for this policy (build system only: whether a target's SOURCES list
  # $<TARGET_OBJECTS:...> expressions)
  sed -i 's/cmake_policy(SET CMP0051 OLD)/cmake_policy(SET CMP0051 NEW)/' "$src/llvm/CMakeLists.txt"
fi

mkdir -p "$out"
cd "$out"
# libstdc++ like clang.exe's mingw build; the -include/-fno-* flags let 2017's sources build with today's GCC.
# The version settings reproduce the NDK's `Android clang version 5.0.300080` string; Android's own
# clang/include/clang/Config/config.h (in the sources) configures the rest as Android's build did.
cmake -G Ninja "$src/llvm" \
  -DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_FLAGS_RELEASE=-O2 -DCMAKE_CXX_FLAGS_RELEASE=-O2 \
  -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++ \
  -DCMAKE_CXX_FLAGS="-include cstdint -include limits -include string -fno-strict-aliasing -fno-delete-null-pointer-checks -fno-lifetime-dse -w" \
  -DLLVM_ENABLE_ASSERTIONS=ON -DLLVM_TARGETS_TO_BUILD="ARM;AArch64" \
  -DLLVM_EXTERNAL_CLANG_SOURCE_DIR="$src/clang" -DLLVM_ENABLE_PROJECTS= \
  -DLLVM_DEFAULT_TARGET_TRIPLE=x86_64-unknown-linux \
  -DLLVM_VERSION_PATCH=300080 -DLLVM_VERSION_SUFFIX= -DCLANG_VENDOR=Android -DLLVM_APPEND_VC_REV=OFF \
  -DLLVM_INCLUDE_TESTS=OFF -DLLVM_INCLUDE_EXAMPLES=OFF -DLLVM_INCLUDE_DOCS=OFF -DLLVM_INCLUDE_UTILS=OFF \
  -DLLVM_BUILD_TESTS=OFF -DCLANG_INCLUDE_TESTS=OFF -DCLANG_INCLUDE_DOCS=OFF \
  -DCLANG_ENABLE_ARCMT=OFF -DCLANG_ENABLE_STATIC_ANALYZER=OFF \
  -DLLVM_ENABLE_TERMINFO=OFF -DLLVM_ENABLE_ZLIB=OFF -DLLVM_ENABLE_LIBEDIT=OFF \
  -DLLVM_ENABLE_OCAMLDOC=OFF -DLLVM_ENABLE_BINDINGS=OFF \
  -DPYTHON_EXECUTABLE="$(command -v python3)" >/dev/null
ninja -j "${JOBS:-16}" clang opt llc
# Android's config.h has CLANG_LIBDIR_SUFFIX "64": the driver looks for its builtin headers under lib64/
ln -sfn lib lib64
# an MSVC-CRT-style qsort for LLVM's array_pod_sort, as on the original's Windows host (docs/toolchain.md#the-windows-host)
gcc -O2 -shared -fPIC -o msqsort.so "$root/experiments/host-qsort/msqsort.c"
"$out/bin/clang" --version | head -1
