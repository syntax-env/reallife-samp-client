# 2026-11-04: arm64 for Control, second pass (wave 6)

**Done:** seven more units link from source on arm64: `carai`, `darkel`, `gamelogic`, `pickups`, `script4`, `script6`
and `FurnitureManager` (rows dropped from `config/nonmatching-arm64.csv`; armv7 and arm64 `make` identical).
`pathfind` 88 -> 92/94 and `carctrl` 124 -> 125/138 functions on arm64. Every change matches both builds; the
leads came from the arm64 line table, its columns and the DWARF's inlined-call lists (`tools/dwcmp.py`):
- `CDarkel::DrawMessages`: the timer read on its own line (241), `TimeExpired -= TimeOfFrenzyStart` in both branches
  (hoisted with no line, after the flag's load). Case 2 assigns `TimeExpired` too (its location list has a range
  there). TimeExpired's location list in ours has an extra range for the timer value alone (unconfirmed shape; noted
  in the source).
- `FurnitureSubGroup_c::GetRandomId`: `return -1` inside the `else` (its line-0 row has the `else` body's column):
  both `return ...->m_refId` sink into one block.
- `CRunningScript::ProcessCommands900To999` case 998: `if (pActiveScripts && !strcmp(..., "strap3")) return 0;` then
  `if (CWidgetHelpText *pHelpText = GetWidget(...))` and `pActiveScripts && !strcmp(..., "heist9")` again (the
  columns put the declaration's null test on its own line, 6143:26).
- `ProcessCommands1100To1199` case 1174: the wheel tests are loops over the function-scope `loop`, unrolled (same
  columns on every wheel; the `orr` takes the new value first).
- `CGameLogic::IsPointWithinLineArea`: `pPointArray[(C + 1) % NumPoints]` and `if (Test2DLineAgainst2DLine(...))
  NumTimesLineCrossed++;` (call and add on one row). The previous pass's ternaries all widened the counter.
- `CCarAI::UpdateCarAI`: the four `*_FARAWAY` null-target cases are `if (pTarget) {...} else Mission = NONE;` (the
  columns have no `!`), so their store merges with the switch-to-close store; and the five `TargetCoors` distances
  are `CMaths::Sqrt(dx * dx + dy * dy)` written out (the DWARF has `CMaths::Sqrt` inlined there, no `Magnitude2D`).
- `CPickup::Update`: the chosen-weapon test is written in both the `MonetaryValue` branch and the `else` (lines 1481
  and 1516).
- `pathfind`: `FindNodeCoorsForScript` declares `AdjNode` and `Dir` first and assigns `Dir.x`/`Dir.y` on their own
  lines; `FindNodeOrientationForCarPlacement` and `FindNodePairClosestToCoors` index `pNodes[...GetRegion()]
  [...GetIndex()]` directly where the DWARF lists no inlined `FindNodePointer`/`IsRegionLoaded` (the `lsr w`/`umaddl`
  shape the first pass suspected in `pathfind.h`; the header is fine). `LoadPathFindData`'s arm64 block (lines
  656-666): the nodes are read as `CPathNodeSerialize` (32-bit list pointers, arm64 DWARF `Arch64Serialize.h:1291`,
  added to `src/Code/Core/Arch64Serialize.h`), copied and widened node by node, then `free`d; plus the DWARF's
  `NodeSwitch` and `N` counters.
- `carctrl`: `FindNodesThisCarIsNearestTo` uses `ThePaths.FindNodePointer(Node2)` (the DWARF has no direct
  `GetRegion`); `FindSpeedMultiplier` and `SteerPlayerWhilstCruising` use `ABS`/`MAX`/`MIN` macros where the DWARF
  has no `CMaths` calls (no code change on either build, DWARF only).

New symptoms: `docs/symptoms/arm64-unrolled-loop-repeats-the-same-columns.md`,
`arm64-direct-pnodes-index-when-no-inlined-call.md`, `arm64-if-else-store-merges-with-the-then-store.md`,
`arm64-statement-repeated-in-both-branches.md`, `arm64-wraparound-index-is-a-modulo.md`.

**Left:**
- `stuntjump` `CStuntJumpManager::Update`: the original lays the `m_bHitReward = true` block out after the `ret` and
  tail-duplicates the `bRestore` test into it. An IR edit confirms it: weighting the last `IsPointWithin` compare
  10:1 or more against the hit block (`!prof`) gives the original's 1560 bytes; 4:1 doesn't. No source found: an
  `if (pVehicle)`/`if (mp_Active)` wrapper (the store's column says five tabs deep), `== false`/`else`, and an inner
  `if` all leave arm64 unchanged. Next: what gives a static 10:1 there (a loop exit? a cold call?).
- `pathfind` `RecordNodesInCircle` (the count in `w0`, `this` moved to `x8`: register allocation only, the location
  lists agree but for that) and `DoPathSearch` (`pTargetNode` spilled across the `memset` in the original, kept in
  `x30` in ours; `StartNode` loaded early).
- `carctrl` (13): `GenerateCarCreationCoors2` (the armv7 FAKEMATCH of #819; spelling the pointer as
  `&pNodes[...][...]` after the region test makes armv7 12 bytes long, as that note says);
  `SteerPlayerWhilstCruising` and `SteerAICarWithPhysicsFollowPath` differ only in the inlined `FindSpeedMultiplier`'s
  schedule (the original computes `Angle / (MinAngle - MaxAngle)` and the compare before the `fmsub`); the caller's
  line (8145) has columns 30/38/69/86 that our `SpeedMultiplierBend = 1.0f - (1.0f - DistanceToLink / 40.0f) * (1.0f
  - SpeedMultiplierBend)` doesn't give, so the caller's formula is spelt differently. The others weren't looked at.
