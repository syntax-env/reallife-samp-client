# 2026-11-04: arm64 for Control and Interiors (source shapes)

**Done:** 12 more units link from source on arm64: `gangwars`, `onsctime`, `roadblocks`, `shopping`, `tag`,
`Interior`, `record`, `script`, `script2`, `script3`, `script7`, `script13` (rows dropped from
`config/nonmatching-arm64.csv`; armv7 stays identical). Also fixed one function each in `stuntjump` (`AddOne`),
`darkel` (`StartFrenzy`), `script4` (case 983) and `script6` (`LoadMissionScript`); those units still differ.

**Learned:** the arm64 build sees source shapes armv7 hides; the arm64 line table (same line numbers as armv7's)
named most of them:
- Statement order where armv7's scheduler made both orders equal: `SetStatus` before `SetCarDoorLocks`,
  `DrivingMode`/`SetStatus` before the flags (gangwars), `m_bPassed`/`m_bFound` before `m_iScore` (stuntjump),
  `TimeLimit` before `TimeOfFrenzyStart` (darkel), `Multiply3x3(...)` then `+= GetPosition()` (script7),
  `SizeOfEachElement * ElementNumber` (script `GetPointerToLocalArrayElement`).
- Conditions: `if (!bCarIsVan || nOrientationToCar != 2) crouch = true; else false;` (roadblocks: `csel` operand order),
  `if (a > x || b > y || c > z) return false; return true;` (Interior `IsPtInside`: early `ret`s),
  `if (scriptIndex >= 65533) ... else return;` (script6).
- Loops: `for (...) ms_bHasBought[i] = false;` instead of `memset` (shopping: the loop idiom's memset isn't a tail
  call), `int32 i = n; while (i--)` (tag: `cmp #2; b.lo` against `cmp #1; b.ls`), `pVehState++; pVehNextState++;`
  (record).
- Split statements: onsctime's clock (`TotalSeconds, Minutes, Seconds` on one line, `Minutes = Minutes % 100`),
  script3's corona id, and the script parameter shapes in `docs/symptoms/arm64-script-params-shapes.md`.
- A pointer that RestoreInfoForCar took from the array, not the parameter (record `SkipToEndAndStopPlaybackRecordedCar`):
  same value, but arm64 reloads it.

**FAKEMATCH:** `Interior_c::CalcExitPts` exit point 4: the test is written inverted (`i != m_numGotoPts`), against the
line table's order; see the comment there and #1959.

**Open (not done):** `cheat.cpp` (`SetStatus` before `SetCarDoorLocks` in `VehicleCheat` matches both builds) and
the other units #1811/#1813/#1815/#1818 are claimed by the maintainer, so untouched. `FurnitureManager`
`GetRandomId` (the original sinks both `return ->m_refId` into one block; ours keeps the first branch's `ret`),
`stuntjump` `Update` (the `m_bHitReward = true` block laid out at the end; the line table puts it at five tabs),
`darkel` `DrawMessages` (the `TimeOfFrenzyStart` load after `bStandardSoundAndMessages`'s), `script4` case 998
(`pActiveScripts` kept, `+0x10` recomputed per `strcmp`), `script6` `ProcessCommands1100To1199` (wheel status
loads `[0]` first but `orr` with `[1]` first; swapping the two `if`s fixes arm64 and breaks armv7).
