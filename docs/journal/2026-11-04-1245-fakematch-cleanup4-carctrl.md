# FAKEMATCH cleanup round 4: carctrl and EventHandler

Batch: #1184, #808 (carctrl.cpp), #995 (EventHandler.cpp); #819 not worked. arm64 oracle and the line table's
columns. Two carctrl.cpp workarounds removed for a natural form, two stand-ins classed as undecidable; three
functions now match arm64 that didn't.

## Done

- #808 `PickNextNodeToChaseCar` / `PickNextNodeToFollowPath`: the columns put the lane-change test and the `MIN`/`MAX`
  clamps one tab deeper than the fast-lane test (clamps' macro at column 33, the fast lane's member at 26; ChaseCar's
  `LaneChangeCounter--` at 42 and its `if` at 9; FollowPath's random test at 8). So they sit in a block of their own,
  and its test folds away: `if (LanesToChooseFrom >= 0) { ... }` (a 3-bit field, always true). Both workarounds go (the
  dead `(void)(LanesToChooseFrom - 1);` and the slow lane's `(Int8)`): the test is the int use at the lanes join the
  `(void)` stood in for, and with the clamps' `LanesToChooseFrom - 1` in the block the slow lane's isn't shared with
  it. armv7 matches; on arm64 `ToFollowPath` now matches (1536 bytes, no form did before) and `ToChaseCar` gives the
  FAKEMATCH form's code exactly (its remaining arm64 differences are common to every form). A plain `{ }` doesn't
  match; `>= 0`, `> -1`, `< 8`, `<= 7` all do on both builds (which one is undecidable). `> 0` and `!= 0` don't.
  Symptom: `docs/symptoms/folded-block-shows-as-one-more-tab.md`.
- `DragCarToPoint` (#1184's function): the columns name the variables. The line-sphere result and the rear height go
  to `RearPoint` (`RearPoint.x = Result.m_vecPosition.x` puts the member at 38; ATan's `/` at 6528:56), not to a
  separate `ResultCoors` (only the final midpoint is `ResultCoors`), and each vertical line's low end is stored in the
  point's `z` before the test, on its own line (`FrontPoint.z = TestHeight - 2.0f` at 6420:29 after `HighPoint.z` at
  6419; `RearPoint.z` at 6477:28 before it at 6478; the stored-poly tests' `FrontPoint.z = TestHeight -
  HeightSampleRangeDown` at 6412:28 and `RearPoint.z` at 6470:27). `HighPoint.z = TestHeight + HeightSampleRangeUp`
  (6414:27). Same armv7 bytes; arm64 now matches (1248 bytes, was 1344: the original merges the rear line's two
  success blocks). Unresolved: 6413:12 is the column of `HighPoint = FrontPoint;`, but a struct copy loads FrontPoint
  as floats on both builds (1112 bytes on armv7), so the draft keeps the x/y copies. Symptom:
  `docs/symptoms/columns-name-a-reused-local.md`.
- #1184 ThisRoadObjectCouldMove stand-in: the call, no call, and `if (ThisRoadObjectCouldMove(...)) return;` after
  `FrontPoint = *pCoors` (the 6369-6385 gap) give the same code on armv7 and arm64 and the same DWARF. Only the layout
  shows the use, so it can't be placed: FAKEMATCH tag turned into a stand-in note (maintainer to confirm). The binary
  has no caller of it at all (no PLT entry either).
- #995: the dead `if (!bAchieveHeading)` branch's body is undecidable: FakeRefGet, an out-of-line call taking
  `float &` or `float *`, and `fDiveChance = MaxRef(fDiveChance, sEdgeClipDist)` through const references give the
  same code on both builds and the same `dwcmp` output; with no by-address use both builds differ. FAKEMATCH tag
  turned into a stand-in note (maintainer to confirm). While there: `sEdgeClipDist` is `static const` (the 's'; the
  original's DIE has neither location nor constant, which an unused static gives and a local constant doesn't).

## Learned

- The `lib/armeabi-v7a/libGTASA.so` shared by the worktrees was overwritten by a relinked build at 12:12 UTC and
  restored at 12:20; a split made in that window compares against the wrong file (only `.symtab`/`.strtab` differ,
  and `make` lists COMDAT-only "differ" objects). Re-split (`make split`) after such a restore.
- arm64 tools from PR #1722 (`tools-arm64-elfmodel`) worked from a scratch copy for `idiff.py`; `funcdiff.py` on main
  already handles arm64 objects named after their unit.

## Next

- #808 `SetCoordsOfScriptCar`'s `__builtin_expect`: still open (nothing new tried this round).
- #819: the `* 28` at column 41 of the NumNeighbours line (one more than `pCurrentNode->NumberAdjNodes` at three
  tabs gives).
- `DragCarToPoint`'s HighPoint copy at 6413:12.
