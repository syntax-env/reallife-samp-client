#!/usr/bin/env bash
# Format the decompiled sources (src/, wip/) with clang-format and the repository's .clang-format
# (docs/workflow.md#formatting). Run it in the devenv shell, or in nix/format-shell.nix (what CI uses).
#
#   tools/format.sh                   format every C/C++ file under src/ and wip/ in place
#   tools/format.sh --check           list the files that aren't formatted; fails if there are any
#   tools/format.sh [--check] FILE... only these files
#
# The style file is passed explicitly, so a .clang-format elsewhere in the tree can't change the result.
set -euo pipefail
cd "$(dirname "$0")/.."

style="--style=file:$PWD/.clang-format"
check=0
if [[ ${1-} == --check ]]; then
  check=1
  shift
fi

if (($#)); then
  files=("$@")
else
  mapfile -d '' files < <(find src wip -type f \( -name '*.cpp' -o -name '*.h' -o -name '*.c' -o -name '*.C' \) \
    -print0 2>/dev/null | sort -z)
fi

if ((!check)); then
  clang-format "$style" -i -- "${files[@]}"
  exit 0
fi

bad=()
for f in "${files[@]}"; do
  clang-format "$style" -- "$f" | cmp -s - "$f" || bad+=("$f")
done
if ((${#bad[@]})); then
  printf '%s\n' "${bad[@]}"
  echo "${#bad[@]} of ${#files[@]} files aren't formatted: run tools/format.sh (docs/workflow.md#formatting)" >&2
  exit 1
fi
echo "all ${#files[@]} files are formatted"
