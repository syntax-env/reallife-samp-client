# 2026-11-04: arm64, `World` links (#1861)

**Done:** `CWorld::ProcessLineOfSight` matches, so `World.cpp` is 90/90 on arm64 (was 89/90) and links; its row is gone
from `config/nonmatching-arm64.csv`. `make` and `make ARCH=arm64` stay identical. No other listed unit lost or gained
a function (funcdiff on all of them before and after), and `tools/arm64link.py` blames no unit outside the list.

The two earlier passes looked at registers. The cause was in the line table:

- The original's last `return` has no row: its compare stays on the previous `file:0` row, so it's merged code. There
  is a `return fRatio < 1.0f;` in the `nStartX == nEndX` arm and in the `nStartY == nEndY` arm, as well as the last one.
- `tools/dwcmp.py --inlined` had one real lead, `GetRepeatSector`'s `x` at an `and`: the inline has statements
  (`x = x & 15;`, `return ms_aRepeatSectors[x + y * 16];`). The columns give `x + y * 120` in `GetSector` too. These
  two change no code here, they fix the DWARF.

**Learned:**

- The AArch64 assertions clang's `-debug-only=regalloc` showed the decision: `refEntityPtr`'s region split takes `x20`
  (`total = 169.08`) where the original took `x27` (169.58). Forcing it with a weight on the first branch moved the
  layout, and 13000 random weight sets never got near. As §5 says, that means logic, not a tie; I'd have saved the
  sweeps by reading the end of the function first.
- `tools/cc.sh --arch arm64 --ir` of a one-function `.ll` with `GTASA_CLANG=linux` does about 50 compiles a second on
  this machine, so a Python hill climb in a thread pool is cheap.
- Symptoms: `docs/symptoms/arm64-no-row-on-the-last-return-means-a-return-per-arm.md`,
  `docs/symptoms/arm64-inlined-parameter-on-a-mask-means-a-statement.md`.

**Unconfirmed:**

- Which arms have the `return`. `x` and `y` arms plus the end, also with one in the general arm, or with one in each of
  its two branches: all give the same bytes. The end-of-function `return` stays (line 1070's `}` has room for it).
- The order of `x = x & 15;` and `y = y & 15;`: only `x`'s has a row (324). `y`'s folds into the `<< 4`.
- `GetSector` and `GetRepeatSector` are defined out of the class in the original (`decl_line` 107, definitions at 301
  and 317). Ours stay in-class and match anyway.

**What's left:** nothing for #1861.
