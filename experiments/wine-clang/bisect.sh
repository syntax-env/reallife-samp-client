#!/usr/bin/env bash
# Find the first optimisation pass after which ndk-clang's and clang.exe's (under wine) IR differ for one unit, with
# -mllvm -opt-bisect-limit=N, use-list orders included (-Xclang -emit-llvm-uselists; metadata numbering is ignored: the debug info's paths differ between the hosts).
#
#   experiments/wine-clang/bisect.sh OUTDIR LO HI [--lib] [--c|--c++] SOURCE [extra flags as in build/units.mk...]
#
# LO must give the same IR (0 does), HI different. Prints the first differing pass (as -opt-bisect-limit=-1 names it).
set -euo pipefail
out=$1 lo=$2 hi=$3; shift 3
here=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$out"
same() {
  local n=$1
  : > "$out/l.ll"; : > "$out/w.ll"
  GTASA_CLANG=linux bash tools/cc.sh "${args[@]}" "$out/l.ll" -S -emit-llvm -mllvm -opt-bisect-limit="$n" -Xclang -emit-llvm-uselists "${extra[@]}" 2>/dev/null
  bash "$here/wcc.sh" "${args[@]}" "$out/w.ll" -S -emit-llvm -mllvm -opt-bisect-limit="$n" -Xclang -emit-llvm-uselists "${extra[@]}" 2>/dev/null
  [[ -s $out/l.ll && -s $out/w.ll ]] || { echo "compile failed at $n" >&2; exit 1; }
  cmp -s <(grep -v '^!' "$out/l.ll" | sed -E 's/!([0-9]+)/!N/g') <(grep -v '^!' "$out/w.ll" | sed -E 's/!([0-9]+)/!N/g')
}
args=() extra=()
while [[ $1 == --* ]]; do args+=("$1"); shift; done
args+=("$1"); shift   # source
extra=("$@")
while (( hi - lo > 1 )); do
  mid=$(( (lo + hi) / 2 ))
  if same "$mid"; then lo=$mid; else hi=$mid; fi
  echo "same up to $lo, differs at $hi" >&2
done
GTASA_CLANG=linux bash tools/cc.sh "${args[@]}" "$out/l.o" -mllvm -opt-bisect-limit=-1 "${extra[@]}" 2>&1 | grep "BISECT: running pass ($hi) "
