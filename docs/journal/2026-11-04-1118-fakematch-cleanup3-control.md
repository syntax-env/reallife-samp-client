# FAKEMATCH cleanup round 3: carctrl, roadblocks, pathfind, phones, stuntjump

Batch: #808, #819 (carctrl.cpp), #662 (roadblocks.cpp), #697 (pathfind.cpp), #233 (phones.cpp), #1162
(stuntjump.cpp); #1184 (carctrl.cpp) not worked. arm64 oracle first, then the IR (docs/decompiling.md §5). One
FAKEMATCH closed as undecidable (with an arm64 fact added to its stand-in), one arm64 layout fix.

## Done

- #697 `CPathFind::CheckGrid`: on arm64 the original's inner counter is 64 bits wide (`ldrsw` on both bounds, `x`
  registers, 64-bit compare) where the old stand-in gave 32 bits. IndVars widens a counter with a `sext` user, so
  the compiled-out checks indexed with `Node`. The stand-in's `printf` now also reads `pNodes[Region][Node]`:
  CheckGrid matches arm64 (104 bytes) as well as armv7, and the DWARF still agrees. Nothing else of the 144-line body
  is recoverable from either build, so the FAKEMATCH tag became a "stand-in" note (undecidable, maintainer to
  confirm). Symptom: `docs/symptoms/arm64-widened-counter-shows-a-dead-body-indexed.md`.
- `phones.h`: arm64's DWARF puts `CPhone::apMessages` at 0x0c and the struct is 0x50 bytes, so the class is packed
  to 4 there; `#pragma pack(push, 4)` around it. armv7 is unchanged; on arm64 `CPhoneInfo::Update` and eight more
  functions of phones.cpp now match (20/21; `FindNearestFreePhone` differs by two float registers, which looks like
  the loop-phi order its `fDistance = 0.0f` initialiser sets for armv7). Symptom:
  `docs/symptoms/arm64-struct-packed-to-4.md`.

## Learned (arm64 checks; FAKEMATCHes kept)

- #233 `CPhoneInfo::Update`: with the pack fix every case list matches arm64 (current, line order with no empty
  labels, either empty label alone). The case-list order is armv7-only (literal pool, hoisted GOT loads): arm64
  can't decide it.
- #1162 `CStuntJumpManager::Update`: arm64 confirms the i8 web. The FAKEMATCH form (and `UInt8`) give the original's
  `orn w11, w11, w12` / `and w11, w11, #1` on arm64; a plain `bool` gives `tst`/`cset` + `orr` and moves registers in
  two blocks. The remaining arm64 difference (the `m_bHitReward = true` block laid out at the function's end, with a
  tail-duplicated `bRestore` test) is the same for every variant tried (SetRestore, plain, UInt8, `SetRestore` on
  `m_bHitReward`, `== true` on IsPointWithin), so it isn't about bRestore. arm64 can't tell SetRestore from UInt8.
- #662 `CreateRoadBlockBetween2Points`: the natural loop (`else break;`, no stop test) gives the same merged `fsub`
  on arm64 (`mov v0, v12` + one `fsub`); the FAKEMATCH form gives the original's two `fsub`s. So arm64 confirms that
  the fold was blocked before the unroll, not how. Its other arm64 differences are a header size (`operator new`
  0x200 against 0x1f8, a member at 0x1d0 against 0x1cc), not the loop.
- #808 `PickNextNodeToChaseCar`/`ToFollowPath`: on arm64 both the FAKEMATCH form and the natural form (neither the
  `(void)` nor the `(Int8)`) are the original's size, but only the FAKEMATCH form gives the original's lane code:
  `sub w9, w20, #1` with no `and #0xffff` (the zext the `(void)` gets) and the slow lane as `add w8, w20, #0xff;
  cmp w20, #0; csel w8, wzr, w8, eq` (i8 arithmetic). With only one of the two, arm64 is 4 bytes off either way. So
  arm64 supports what the two workarounds encode; the spelling is still unknown. Both functions have other arm64
  differences common to every form (two member loads in the other order, a `mov #0xe` placement).
- #808 `SetCoordsOfScriptCar`: arm64 matches with and without `__builtin_expect`. An IR sweep of the natural form
  (every single-instruction move within each block, 850 variants, code generation only) has no match: not an
  instruction order. The line table has the test at 2123:6 (the condition's column), which doesn't tell
  `if (bAddOffset)` from the builtin.
- #819 `GenerateCarCreationCoors2`: arm64 is too far off to judge the node-pointer order (2884 against 2928 bytes, a
  frame 16 bytes larger, registers moved from the prologue on).
- `tools/funcdiff.py` on arm64 objects whose static initialiser has another name (scratch copies) still crashes in
  `elfmodel.py` (`.rel.plt`); naming the scratch file after the original unit avoids it. `idiff.py` on arm64 crashes
  always; a small capstone/difflib script did the alignment.

## Next

- #808: a source that gives the zext at the lanes join and the i8 slow lane on both builds (lines 5953-5971 have no
  rows).
- #662: what blocks InstCombine's fold before the unroll but not after (see the issue's notes).
- The arm64 header sizes `CreateRoadBlockBetween2Points` shows (0x1f8 / 0x1cc), and `FindNearestFreePhone`'s phi
  order on arm64.
