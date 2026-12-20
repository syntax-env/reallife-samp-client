# 2026-10-30: Core/Main.cpp from source (#129)

## Done

- `RenderScene` matches, so `Main.cpp` moved from `wip/` to `src/Code/Core/` (32/32 functions, nothing taken from
  the original). This closes chunk #129 (Code/Core 8/18). `make` is identical.
- ToggleDebugFPS's own 16-aligned `.text` input section needed nothing: the compiled unit relinks identically.
- No FAKEMATCH. The fix is the block structure that the line table's columns show.

## Learned

- The original's redundant `movs r0, #3; cmp r0, #3` came from nesting, not from a late-folded constant. The water
  test (`if (bUnderWater || TypeOfMirror == 3) {} else {...}`) is at two tabs: its `||` is at column 19. So it
  follows the `if (TypeOfMirror != 3) { RenderFadingInUnderwaterEntities(); }` block instead of sitting in it. The
  test before `RenderFadingInEntities` is one condition, `TypeOfMirror != 3 || Get(MS_CarReflections) == 3`, with
  one call (line 3396; machine tail duplication makes the second copy). The `MobileSettings::Get(MS_Visuals) == 3`
  sun reflection test belongs inside the `TypeOfMirror == 0` block (its `if` is at column 9, four tabs).
  The draft's comment said everything else matched, but `tools/idiff.py` ignores PC-relative offsets, so a
  `cbnz` with the wrong target looks aligned. Once the sizes agree, `funcdiff.py -v` shows it. Symptom: `docs/symptoms/line-columns-give-nesting-depth.md`.
- Columns in this binary: a leaf condition's compare takes the leaf's start column, and the branch of the first
  operand of `||`/`&&` takes the operator's column. Tabs count as one column, so column = tabs + 1 for a statement
  and tabs + 5 for an `if (` condition.
- Line 3359 has a `TypeOfMirror` load (column 7, two tabs) that the 3376 test reuses: probably an `if` whose body
  is commented out. It doesn't change the code, so the source leaves it out. **Unconfirmed**.

## Next

- Nothing left in this unit.
