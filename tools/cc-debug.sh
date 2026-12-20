#!/usr/bin/env bash
# Compile one file with tools/cc.sh's flags (the original game's), but with the assertions-enabled clang built from
# NDK r15c's sources by tools/build-debug-clang.sh (build/clang-r15c-build/bin/clang), so -mllvm -debug-only=<pass>
# and the like work. Its code is clang.exe's (docs/toolchain.md#a-debug-build-of-the-compiler); a trace doesn't
# change the object.
#
#   tools/cc-debug.sh [--arch armv7|arm64] [--lib] [--c|--c++|--ir] <source> <output.o> [extra flags...]
#
# Same options as tools/cc.sh; everything after <output.o> goes to clang, e.g.
#   cc-debug.sh src/Code/Maths/General.cpp /tmp/g.o -Isrc -mllvm -debug-only=regalloc 2> trace.txt
#   cc-debug.sh X.cpp /tmp/x.o -Isrc -mllvm -print-after-all -mllvm -filter-print-funcs=_ZN7CFoo3BarEv
#   cc-debug.sh X.cpp /tmp/x.ll -Isrc -S -emit-llvm -Xclang -disable-llvm-passes   (-S: text written to <output>)
#
# CC_DEBUG_CLANG=<path> runs another clang with the same flags; CC_DEBUG_CLANG=ndk-clang CC_DEBUG_MSQSORT=0 gives
# exactly `GTASA_CLANG=linux tools/cc.sh`'s object. Needs the project's dev shell ($ANDROID_NDK_HOME). The flag list
# is copied from tools/cc.sh: keep it in step.
set -euo pipefail

here=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)/build/clang-r15c-build
lib=0 lang= arch=${GTASA_ARCH:-armv7}
while [[ $# -gt 0 && $1 == --* ]]; do
  case $1 in
    --arch) arch=$2; shift ;;
    --lib) lib=1 ;;
    --c) lang=c ;;
    --c++) lang=c++ ;;
    --ir) lang=ir ;;
    *) echo "unknown option $1" >&2; exit 2 ;;
  esac
  shift
done
src=$1 out=$2; shift 2
[[ -z $lang ]] && { [[ $src == *.c ]] && lang=c || lang=c++; }
[[ -n ${ANDROID_NDK_HOME:-} ]] || { echo "cc-debug.sh: ANDROID_NDK_HOME isn't set: run it in the dev shell" >&2; exit 2; }

# arm64 IR runs on this build's opt and llc, as tools/cc.sh runs it (clang -x ir loses -ffp-contract=fast; see there):
# the same object, and -mllvm -debug-only=... traces go to both
if [[ $arch == arm64 && $lang == ir ]]; then
  [[ ${CC_DEBUG_MSQSORT:-1} == 1 ]] && host=windows || host=linux
  GTASA_CLANG=$host GTASA_LLVM_BUILD=${GTASA_LLVM_BUILD:-$here} \
    exec "$(dirname "${BASH_SOURCE[0]}")/cc.sh" --arch arm64 --ir "$src" "$out" "$@"
fi

case $arch in
  armv7)
    flags=(
      -target armv7-none-linux-androideabi
      -gcc-toolchain "$ANDROID_NDK_HOME/toolchains/arm-linux-androideabi-4.9/prebuilt/linux-x86_64"
      --sysroot="$ANDROID_NDK_HOME/sysroot"
      -isystem "$ANDROID_NDK_HOME/sysroot/usr/include/arm-linux-androideabi"
      -D__ANDROID_API__=24
      -march=armv7-a -mthumb -mfpu=neon -mfloat-abi=softfp
      -O2 -g -fpic -fno-strict-aliasing -fstack-protector -funwind-tables -fno-math-errno
    ) ;;
  arm64)
    flags=(
      -target aarch64-none-linux-android
      -gcc-toolchain "$ANDROID_NDK_HOME/toolchains/aarch64-linux-android-4.9/prebuilt/linux-x86_64"
      --sysroot="$ANDROID_NDK_HOME/sysroot"
      -isystem "$ANDROID_NDK_HOME/sysroot/usr/include/aarch64-linux-android"
      -D__ANDROID_API__=24
      -O2 -g -fpic -fno-strict-aliasing -fstack-protector -funwind-tables -fno-math-errno -ffp-contract=fast
    ) ;;
  *) echo "tools/cc-debug.sh: --arch is armv7 or arm64" >&2; exit 2 ;;
esac
if [[ $lang == c++ ]]; then
  flags+=(-x c++ -std=gnu++14 -fno-exceptions -fno-rtti
    -isystem "$ANDROID_NDK_HOME/sources/cxx-stl/llvm-libc++/include"
    -isystem "$ANDROID_NDK_HOME/sources/android/support/include"
    -isystem "$ANDROID_NDK_HOME/sources/cxx-stl/llvm-libc++abi/include")
elif [[ $lang == ir ]]; then
  flags+=(-x ir -Wno-unused-command-line-argument)
fi
[[ $lib == 0 ]] && flags+=(-ffinite-math-only)

# The NDK's builtin headers (the ones ndk-clang and clang.exe use: the same as this build's lib/clang/5.0.300080/include
# but for Android's stdatomic.h and the OpenMP/sanitizer extras), so even the DWARF's include paths come out the same
# as ndk-clang's. CC_DEBUG_OWN_HEADERS=1 uses this build's own (lib64 -> lib, the Android config's libdir suffix)
[[ ${CC_DEBUG_OWN_HEADERS:-0} == 1 ]] ||
  flags+=(-resource-dir "$ANDROID_NDK_HOME/toolchains/llvm/prebuilt/linux-x86_64/lib64/clang/5.0.300080")

# LLVM's array_pod_sort is the host's qsort: glibc's leaves equal elements in another order than the original's
# Windows host (msvcrt) did, which changes a few functions (Automobile.cpp's UpdateWheelMatrix;
# docs/toolchain.md#the-windows-host). msqsort.so (experiments/host-qsort/msqsort.c, built by tools/build-debug-clang.sh) is an
# MSVC-CRT-style qsort; with it this clang gave clang.exe's code on every unit tried. CC_DEBUG_MSQSORT=0 leaves glibc's
if [[ ${CC_DEBUG_MSQSORT:-1} == 1 ]]; then
  [[ -f $here/msqsort.so ]] || { echo "cc-debug.sh: no $here/msqsort.so: run tools/build-debug-clang.sh (or CC_DEBUG_MSQSORT=0)" >&2; exit 2; }
  export LD_PRELOAD=$here/msqsort.so${LD_PRELOAD:+:$LD_PRELOAD}
fi

compiler=${CC_DEBUG_CLANG:-$here/bin/clang}
[[ -n ${CC_DEBUG_CLANG:-} || -x $compiler ]] || { echo "cc-debug.sh: no $compiler: run tools/build-debug-clang.sh" >&2; exit 2; }
mkdir -p "$(dirname "$out")"
exec "$compiler" "${flags[@]}" -c "$src" -o "$out" "$@"
