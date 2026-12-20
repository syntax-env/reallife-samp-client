# 2026-10-31: Code/Vehicles/Automobile.cpp from source (chunk #184)

**Done:** `Automobile.cpp` moved from `wip/` to `src/`: all 133 functions match with `clang.exe`, the build's
compiler since the toolchain change (`docs/journal/2026-10-31-0300-wine-clang-toolchain.md`), and `make` is identical.
Only its comments changed (the first comment and `UpdateWheelMatrix`'s, which now say the Linux `ndk-clang` gets
130/133 because of the host's `qsort`). Chunk #184's only unit, so the chunk is done.

**Learned:** nothing new beyond the toolchain entry: the source was already right; the compiler's host decided it.

**Next:** this needs the toolchain change on `main` first: CI and `tools/verify-pr.sh` compile with `main`'s tools,
and with `ndk-clang` `UpdateWheelMatrix` (and the tail-call offsets after it) doesn't match.
