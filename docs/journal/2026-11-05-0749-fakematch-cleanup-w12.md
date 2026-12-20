# 2026-11-05: FAKEMATCH cleanup, wave 12 (#1967, #1959, #1955 closed)

**Done**

- `GameState.cpp`, `SaveGameForPause` (#1967): the `if (!(state != eExitSave && saveSlot == 8)) saveSlot = 9;` is an
  if/else again: `if (state != eExitSave && saveSlot == 8) saveSlot = 8; else saveSlot = 9;`. The original's columns
  (`\tif(state != ...`: the `!=` at 11, the `&&` at 24) leave no room for `!(`, and its two lines (533 starts the next
  test) fit both arms on line 532, which has no row: ours gives the same rows (3 and 1 on armv7, 2 and 1 on arm64).
- `Interior.cpp`, `Interior_c::CalcExitPts` (#1959): exit point 4's test is exit point 0's three-way test, copied:
  `if (i == 0) {...} else if (i == m_numGotoPts) {...} else {...}`. `i` starts at 1 and steps by 2, so the first test
  is never true and leaves no code; the original's lines are exit point 0's plus 106 (the `else if` at 500 like 394,
  `m_numGotoPts - 1` at 503 like 397, `i - 2` at 510 like 404), and both builds match without the inverted test.
- `savegame_overlay.cpp`, `CAudioEngine::Load` (#1955): the `memcpy` is the original's shape. On arm64 the original's
  `CGrassRenderer::AddTriPlant` (`*pDstPlant = *pSrcPlant`, which links from source) copies 100 of `PPTriPlant`'s 104
  bytes, so the original's structs with a `CVector` member weren't POD for layout either, and an assignment couldn't
  have copied all 48 bytes of `tMissionSlotSettings`. FAKEMATCH tag removed, evidence in the comment.
- Released with notes (not solved): #1961, #2034, #1962, #2025, #2009, #2023; #530's text updated to the current
  (wave 11) FAKEMATCH. #2066 not worked.
- Checks: `make` and `make ARCH=arm64` identical; FAKEMATCH count 42 → 39.

**Learned**

- A block whose arms come out in the wrong hoist order on arm64 may be a copy of a sibling block with a dead first
  test: compare the free lines with the sibling's layout (`docs/symptoms/arm64-a-never-true-copied-test-sets-the-hoist-order.md`).
- Whole-struct copies including tail padding on arm64 are `memcpy`s in this game: its `CVector` structs are non-POD
  (`docs/symptoms/arm64-a-whole-struct-copy-with-tail-padding-is-a-memcpy.md`). The DWARF can't tell `CVector() {}`
  from a defaulted constructor; the copy size in another function can.
- #2034 (`TestMatrix`): arm64 matches with only `x` stored as an integer (`*(int32 *)&...x = 0`) and y, z in source
  order; armv7 alone needs z before y. All the store lines' `=` are 10 columns further than `\t\tpTempMatrix->up.x =`
  puts them, and the blocks are 17 lines apart: the original's blocks are spelled differently from the draft's.
- #1962 (`RescaleChannelVolumes`): the early `sxth` (1099:27) sits one column before `m_pPhysicalAudioChannels` (28);
  in our builds a cast's sign extension takes its operand's start column, so the original's operand started at 27
  (`(Int16)(m_p...->GetLength())` with 3 tabs fits), but that form misses arm64: the IR needs the `(int)` sext that
  EarlyCSE merges with the divisor's sext (`-print-after-all`: with `(int)(Int16)` the divisor's `sext i16 to i32` is
  CSE'd into the definition's, InstCombine then keeps `sitofp i16`; without it InstCombine widens the use to
  `shl`/`ashr` on i32 and the `sxth` stays at the division).
- #1961 (`RenderFogEffect`): `tools/m2rorder.py` shows no first-batch alloca population that gives `OurFoggyness`'s
  phi before `EFFECTSIZERADIUS`'s when they're declared in the DWARF's order (every alloca after `Size` takes phis),
  and promoting `OurFoggyness` in a later batch (an empty by-reference helper) doesn't reorder the two selects
  either: the order is decided elsewhere (FoldTwoEntryPHINode's input).

**Next**

- #1961: dump arm64's IR around the first SimplifyCFG after SROA to see what orders the two selects; line 419's
  `CWeather::Foggyness` load at column 22 doesn't fit `OurFoggyness = CWeather::Foggyness;`, so that statement is
  spelled differently.
- #2009: `SetUsesCollisionRecords(false);` (the header's setter) also matches both builds; the binary can't choose.
