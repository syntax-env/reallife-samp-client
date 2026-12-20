# 2026-11-03: CWidgetMissionTimers::Draw matches (#1213)

**Done**

- `CWidgetMissionTimers::Draw` matches, so `WidgetMissionTimers.cpp` builds entirely from source and its row is gone
  from `config/nonmatching.csv`. `make` is identical.
- The fix was two `(int)` casts on `CSprite2d::DrawBarChart`'s width (`(int)(m_RectScreen.Width() * 0.39)`) and
  height (`(int)(fCellHeight * 0.575f)`). The original converts both with `vcvt.s32` followed by `uxth`/`uxtb`
  (rows 234:20 and the hoisted 211:61). Ours passed the floats straight to the `unsigned short`/`unsigned char`
  parameters, which gives `vcvt.u32`.

**Learned**

- The row's note blamed the counter loop's register allocation of `this`, but that was a side effect. The
  conversions are far down in the drawing loop, and `idiff.py -m` folds them away. `idiff.py`'s full alignment
  shows them. With the casts in, the allocator's split of `this` and the init loop's registers come out as in the
  original (symptom file `register-split-from-a-conversion-elsewhere.md`).
- `tools/cc-debug.sh` compiles this unit in about a second and gives the same code as `clang.exe`. That made it
  quick to try variants.
- The original's columns show its style: `Name ( args )` calls and `if ( x )` tests. Line 120's columns
  (`if ( ! strcasecmp`) indent it one tab deeper than the `else AsciiToGxtChar` at line 153. That spacing doesn't
  change the code.
