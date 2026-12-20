# Nonmatching sweep 10: remote.cpp and Fire.cpp's rows match, DWARF fixes and notes on four more

## Done

- **#1197 remote.cpp**: `CRemote::GivePlayerRemoteControlledCar` and `TakeRemoteControlOfCar` match. The AutoPilot
  stores are `TempAction`, `DrivingMode`, the speed chain, `Mission`, a blank line, then the lane chain. The line
  table's gaps (147, 149, 152 in `TakeRemoteControlOfCar`) leave room for the merged byte stores. The 32-bit lane
  store takes the inner `=`'s column, as in the original (`docs/symptoms/merged-byte-stores-fill-line-gaps.md`).
- **#1201 Fire.cpp**: `CCreepingFire::TryToStartFireAtCoors` matches. The original sets `TestCoors.z` and passes
  `TestCoors` to `StartFire`, not `NewFireCoors` (`docs/symptoms/local-copy-passed-after-a-member-store.md`).
- **#1192 AEGlobalWeaponAudioEntity.cpp**: the fog horn and waterfall constants are `static const` (the DWARF gives
  them no location); dwcmp is clean. The row stays (literal pool order).
- **#1198 script12.cpp**: cases 2332 and 2345 go through `ArrayIndex = -ModelIndex;` as the location list shows.
  The row stays (stack slots).
- **#1193 AEScriptAudioEntity.cpp**: `ProcessMissionAudioEvent`'s cases follow the original's order now. Each
  case's Event constants and inlined `GetPosition` call lines show it: the door cases after 1181/1182, 1159 after
  1132, 1126 after 1156, 1079 after 1080. dwcmp is clean. The bytes, and the pool-order difference, don't change.
- Notes updated for `FillZonesWithGangColours` (#1205) and `BlendAnimation` (#1189).

## Learned

- `ServiceAmbientGunFire`: in states 2 and 4 the original's `pFogHorn` GOT load has line 0 and the previous row's
  column (no DebugLoc). That fits a load that was merged or hoisted (InstCombine phi-arg folding, SimplifyCFG
  hoist/sink: all of them drop the location) into the time-test block, then sunk back by MachineSink. Its pool
  entry would then be created first. **Unconfirmed**: no source shape found yet.
- `BlendAnimation`: `bool8 blendOut = TRUE; if (facial != isFacial) blendOut = FALSE; if (blendOut) {...}` in the
  else-if body gives blendOut's location list exactly (=1, then =0 at the facial `teq`). SimplifyCFG speculates the
  `dbg.value`. It builds 524 bytes in every spelling tried, though, so the row stays at the draft's form.
- `ProcessCommands2300To2399`: `CVector TempVec, CentreVec;` (TempVec first) fixes 2332's and 2361's slots, but
  swaps the same two slots in 2376, 2384 and 2396. Those cases may use some other object than TempVec/CentreVec.
- `FillZonesWithGangColours`: the Gang loop's body sits one tab deeper than its `for`, so there's one more brace
  level. It can't change codegen, so the register difference has another cause.
- `CWorld::ProcessLineOfSight` (#1204, not claimed): the `YWithThisX` lines use an 18-character macro on the tile
  (`MACRO(StartTileX + 1)` at column 36, all its tokens on one column), written `(... - vecStart.x) * DiCo` in
  both the first and the loop line. DiCo is hoisted into the `vecEnd.x > vecStart.x` block before Reassociate in
  ours too. The original's DiCo-first operand order means DiCo's rank is below the tile term's. The tile term
  probably depends on a value from the branch's own block. **Unconfirmed**.
- `AffectPadFromKeyBoard` (#1200, not claimed): the original's `MobileMenu::IsActive` (MobileMenu.h:175) fits
  `return screenStack.n() > 0 || pendingScreen ...;` on its own line at two tabs (`||` at column 30, `pendingScreen`
  at 33). That spelling doesn't change the `orrs` operand order.

## Next

- The leads above, for `ServiceAmbientGunFire`, `ProcessLineOfSight` and `ProcessCommands2300To2399`'s slots.

**Correction (2026-11-03):** The extra gang-loop level was a useful lead beyond
bare braces: iterating ten entries with a conditional selecting gang indices 0, 1
and 2 matches `FillZonesWithGangColours`. The condition folds away but changes
block order before register allocation. See
[the matching investigation](2026-11-03-1349-zone-gang-colours-match.md).
