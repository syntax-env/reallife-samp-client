# 2026-10-31: A sweep for declare-then-assign locals

**Done:** looked for the shape that closed `DecompressIntoFullMatrix` (#845) and record.cpp (#881) across every function
that doesn't match: a local the original declares on one line (`CVector ThirdVec;`) and assigns on a later one
(`ThirdVec = CrossProduct(...)`), where the draft writes `CVector ThirdVec = CrossProduct(...)`, and the other way
round. Units in open pull requests (record, pickups, TaskCarAccessories) and `WeaponEffects.cpp` were left out.

- **Detector** (a scratch script, not committed): for each local of each non-matching function, its own and those
  of its inlined callees (following abstract origins, as `tools/dwcmp.py` does), check whether the line table has a
  row at its declaration line (`decl_file:decl_line`) in the original and in ours. No code there in the original but
  code in ours flags a split (the original declared it with no initialiser); code in the original but none in ours
  flags a merge. It finds record.cpp's `ThirdVec` inside the inlined `RestoreInfoForMatrix`.
- **Targets:** 638 non-matching functions in 147 objects (the `wip/` drafts' `funcdiff` mismatches and the
  `config/nonmatching.csv` rows). 189 have at least one flagged local: 555 flags, 425 distinct source lines (165
  split, 260 merge). 64 flags are in `OSWrapperInt.cpp`'s unity build, whose non-matching functions wait for the
  unit's layout (skipped); 16 are in shared headers.
- **Applied mechanically** on scratch copies: a split as `T x;` just before the statement and at the top of its
  block (and `int i; for (i = ...)` for loop counters), a merge when the draft has `T x;` and a later `x = ...;` at
  the same depth. 250 variants compiled with the Linux clang, then again with clang.exe; the headers' loop splits by
  hand with a full `make compile`.

**Results:**

| Function | Unit | Change | Before → after |
|---|---|---|---|
| `CEntityScanner::ScanForEntitiesInRange` | PedIntelligence (wip, #159) | `int x; for (x = iLeft; ...)` (DWARF: `y` at 307, `x` at 310) | 0.993 → **matches** |
| `CTrain::AddNearbyPedAsRandomPassenger` | train (wip, #191) | `CVector vWorldDoorPos, vLocalDoorPos;` (both at 2176), `vLocalDoorPos = mInvTrainMat * vWorldDoorPos;` | 0.884 → 0.962, 1128 → 1096 bytes (original 1112) |

**Learned:**

- **The signal is weak on its own: 2 of ~250 variants helped, 3 made a function worse, the rest changed nothing.**
  Most flags are noise: a declaration whose initialiser is a parameter copy or a constant has no code at its line
  either way, scheduling moves code off a line, and an initialiser that continues on the next line leaves the
  declaration line empty in ours (187 of the 260 merge flags already had an initialiser).
- **The line table's columns tell the true cases apart.** A `for` whose first row is just past `for(` (column 6
  with one tab) starts with `i = ...`, not `int i = ...`: `CPointRoute::From`/`Remove` (Route.h:65/158) and
  `CDecisionMaker::SetDefault` (PedIntelligence.h:1054) have that shape, but splitting them in our headers changed
  no function (`build/wip-matching.csv` identical), so they stay as they were. A call's column likewise says whether
  a type preceded the name on its line.
- **Where the declaration goes can matter apart from the split:** `CFileLoader::ReloadPaths` moves 0.898 → 0.903
  only with `u_native id;` at the top of the function, above the DWARF's other locals (its line is 864, after
  `pathType`); at the DWARF's place it changes nothing. Not applied.
- New symptom: `docs/symptoms/loop-counter-declared-before-its-for.md`.

**Next:** the shape is worth checking by hand where a near-miss's difference is a register or a copy's schedule
near a local whose declaration line has no code in the original; the mechanical sweep has run its course.
