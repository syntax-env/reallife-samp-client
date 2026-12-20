#!/usr/bin/env bash
# tools/cc.sh's exact flags, but compiled by the Windows NDK r15c clang.exe under wine (experiments/wine-clang/README.md).
#
#   WINE_CLANG=/path/to/windows-x86_64/bin/clang.exe experiments/wine-clang/wcc.sh [--lib] [--c|--c++] <source> <output.o> [extra flags...]
#
# The headers are the Linux NDK's ($ANDROID_NDK_HOME), reached through wine's Z: drive. -MMD/-MF/-MQ/-MP are dropped.
set -euo pipefail
: "${WINE_CLANG:?set WINE_CLANG to the Windows NDK r15c clang.exe}"
export WINEDEBUG=${WINEDEBUG:--all}

lib=0 lang=
while [[ $# -gt 0 && $1 == --* ]]; do
  case $1 in
    --lib) lib=1 ;;
    --c) lang=c ;;
    --c++) lang=c++ ;;
    *) echo "unknown option $1" >&2; exit 2 ;;
  esac
  shift
done
src=$1 out=$2; shift 2
[[ -z $lang ]] && { [[ $src == *.c ]] && lang=c || lang=c++; }

flags=(
  -target armv7-none-linux-androideabi
  -gcc-toolchain "$ANDROID_NDK_HOME/toolchains/arm-linux-androideabi-4.9/prebuilt/linux-x86_64"
  --sysroot="$ANDROID_NDK_HOME/sysroot"
  -isystem "$ANDROID_NDK_HOME/sysroot/usr/include/arm-linux-androideabi"
  -D__ANDROID_API__=24
  # clang.exe comes without its builtin headers (lib64/clang/5.0.300080/include); use the Linux NDK's, the same files
  -resource-dir "$ANDROID_NDK_HOME/toolchains/llvm/prebuilt/linux-x86_64/lib64/clang/5.0.300080"
  -march=armv7-a -mthumb -mfpu=neon -mfloat-abi=softfp
  -O2 -g -fpic -fno-strict-aliasing -fstack-protector -funwind-tables -fno-math-errno
)
if [[ $lang == c++ ]]; then
  flags+=(-x c++ -std=gnu++14 -fno-exceptions -fno-rtti
    -isystem "$ANDROID_NDK_HOME/sources/cxx-stl/llvm-libc++/include"
    -isystem "$ANDROID_NDK_HOME/sources/android/support/include"
    -isystem "$ANDROID_NDK_HOME/sources/cxx-stl/llvm-libc++abi/include")
fi
[[ $lib == 0 ]] && flags+=(-ffinite-math-only)

# drop dependency-file flags (and their arguments)
extra=()
while [[ $# -gt 0 ]]; do
  case $1 in
    -MMD|-MP|-MD) ;;
    -MF|-MQ|-MT) shift ;;
    *) extra+=("$1") ;;
  esac
  shift
done

# clang.exe can't write an output whose path (or its temporary's, the path plus a suffix) is longer than Windows'
# MAX_PATH (260): it fails with "unable to open output file ... 'Invalid argument'". Write it into $WINE_TMP (a short
# directory) and move it.
mkdir -p "$(dirname "$out")"
tmp=$(mktemp "${WINE_TMP:-$(dirname "$out")}/wccXXXXXX.o")
trap 'rm -f "$tmp"' EXIT
wine "$WINE_CLANG" "${flags[@]}" -c "$src" -o "$tmp" "${extra[@]}"
mv "$tmp" "$out"
