# 2026-11-02: DragCarToPoint's DWARF follows the original (#1184, part)

Session: ai_2.

**Done**

- `CCarCtrl::DragCarToPoint` (`Control/carctrl.cpp`): the three `tools/dwcmp.py` differences from #1184 are gone,
  and the bytes are unchanged (carctrl.o 138/138, `make` identical):
  - Line 6388: `Line.m_vecEnd = Line.m_vecStart + 1.5f * CVector(VecAlongLength.x, VecAlongLength.y, 0.0f);`. The
    original inlines one `operator+` and one `operator*` there, with `operator+`'s `v1` in `r0` (a reference to
    `Line.m_vecStart`). The draft's `CVector((RearPoint + ...).x, (RearPoint + ...).y, 0.0f)` had two `operator+`s.
    Writing `RearPoint + ...` and then `.z = 0.0f` gave the z store its own line row, which the original doesn't
    have.
  - `CosElevation`/`SinElevation` right after `Elevation` (lines 6529/6530).
  - `MIN`/`MAX` macros for the steer clamp (no `CMaths::Min`/`Max` in the original).
- Left: `dwcmp --inlined` reports `GetMatrix@6538`'s `this` with no location in the original (ours `r4`), and the
  `ThisRoadObjectCouldMove` stand-in is still a FAKEMATCH.

**Learned**

- Line map for whoever continues #1184 (original ↔ ours): 6348 ↔ the `FramesFloating` test, 6358 ↔ `OldForward`,
  6368 ↔ `FrontPoint = *pCoors`, 6386 ↔ `CColLine Line;`. Between `FrontPoint` and `Line` the original has 17
  lines with no rows, ours 2: the biggest code-less block in the function, and the likeliest place for the use of
  `ThisRoadObjectCouldMove`, which folds away.
- `tools/lines.py` prints only `?` on a machine where pyelftools can't read the line table here. `llvm-dwarfdump
  --debug-line` filtered to the function's address range works. `tools/dwcmp.py` needs an `llvm-cxxfilt` that takes
  `-p` (LLVM 15+; GNU `c++filt -p` does the same).

**Next**

- #1184's stand-in: try a folded `ThisRoadObjectCouldMove(...)` test in the 6369-6385 gap.
