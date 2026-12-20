# 2026-11-15: `CVehicle::GetBodyDirtLevelUInt8` with its mask, after the class (#2638, wave 25)

## Done

- **#2638 (`src/Code/Vehicles/Vehicle.h`, `Vehicle.cpp`):** `CVehicle::GetBodyDirtLevelUInt8` is declared in the
  class and defined after it (the original's DWARF: declaration at vehicle.h:783, abstract definition at 1011), as
  `return (uint32)this->nBodyDirtLevel & 0xF;`. `CVehicle::Render`, its only user, drops its own `& 0xf`:
  `RemapDirt(pModelInfo, GetBodyDirtLevelUInt8())`.
- Checked against the build before it, on both targets:
  - `make` and `make ARCH=arm64` identical; `tools/verify-pr.sh --ref HEAD` passes.
  - 150 units recompile on each architecture; only `Vehicle.o` changes, and only in its debug sections
    (`llvm-objcopy --strip-debug` before and after compare equal). The other 149 come out byte-identical: the
    in-class declaration keeps its line, and an inline nobody calls emits nothing.
  - `tools/dwcmp.py -a --inlined --types --scopes` on `Vehicle.o`: the same output before and after, on both.
  - Render's rows for the getter are now the original's, `is_stmt` flags included: armv7 load / `vcvt.u32.f32` /
    `and` at 667:26 / 667:20 / 667:41 (the original's 1013:23 / 1013:17 / 1013:38, +3 columns for four spaces against
    a tab), then the call at Render's line; arm64 the same with the call's `mov x0, x20` between the load and the
    `fcvtzu`, as in the original. Before, ours had one row at the in-class line for load and convert and the `and` on
    Render's line.
  - `tools/dwarf2h.py lib/armeabi-v7a/libGTASA.so --check-src src`: 568/568.
- `docs/decompiling.md`'s float-to-unsigned row quotes the new form.

## Learned

- **The original's line 1013 is `\treturn (uint32)this->nBodyDirtLevel & 0xF;`.** A scratch file in its style gives
  exactly 23 / 17 / 38 with `this->`: the load at the member name after `this->` (23), the conversion at `this` (17),
  the `&` at 38. Without `this->` the load and the conversion share one row at the member (17), which no copy in the
  original has. `uint32` against `UInt32` can't be told (same width, a cast's type leaves no DWARF).
- **An explicit `this->` splits a member load's row from the conversion's.** Clang 5 gives the load the member
  name's column and a cast of it the start of the member expression (`this`); with an implicit `this` both are the
  member name, one row.
- **Render's own `& 0xf` was decidable from the rows**, though clang folds it: with it kept, InstCombine keeps
  Render's `and` and its location (586:71, Render's line), on both architectures; without it, the getter's `and`
  survives with the getter's row, as in the original (1013:38, with Render's call at 890:3 right after). So the
  original's Render passes the getter's result unmasked.

## Decided

- Adopted PC's form, with the `this->` the columns point to, and dropped Render's mask.

## Next

- Nothing left for #2638.
