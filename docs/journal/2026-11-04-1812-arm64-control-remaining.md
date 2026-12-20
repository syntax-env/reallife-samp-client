# 2026-11-04: arm64 for the remaining Control chunks, Buildings and Bugstar

**Done:** five more units link from source on arm64: `script9`, `script10`, `script12`, `IplStore` and
`BugstarInterface` (rows dropped from `config/nonmatching-arm64.csv`; armv7 stays identical, `make ARCH=arm64`
identical). With them `BugstarPC`, `autopilot` and `Building` (already linking with main's tools) close #1846; #1770
(Buildings) and the script chunks are done too. Functions matching on arm64 in the ten units worked: 452 -> 496 of
519 (carctrl 122 -> 124, carai 21 -> 25, gamelogic 26 -> 28, pathfind 85 -> 88, pickups 46 -> 51, script9 45 -> 49,
script10 53 -> 58, script12 9 -> 12, IplStore 30 -> 33, BugstarInterface 15 -> 28). All from the arm64 DWARF and
line table:
- **Locals the DWARF lists** that our source folded into expressions: `vecCentreOfEllipseToPoint` and the separate
  `/=` lines (`CTheScripts::IsPointWithinSearchLight`), `ObjectPos`/`distance_to_player`
  (`IsObjectWithinBrainActivationRange`), `bStuckFlag`/... and `NumberOfNodesToCheck` (script10 case 1839),
  `MinX`..`MaxZ` with three swap blocks and `tempfloat` (case 1926, `fmaxnm`/`fminnm` per axis), `NewX`.. and
  `fRadius`/`fHeading` (script12 restart cases), `temp_float`/`temp_float2` (`AddShakeSimple`), `ReturnVal` and
  `Link` with early returns (`FindLinkBetweenNodes`), `Neighbours` with an early `return false`
  (`TestCrossesRoad`, `TestForPedTrafficLight`), `int name_len = 0;` then the `strlen` (the DWARF's `const 0`,
  `CBug::BeginField`), and `Coors`, the floats and `DistToPlayer` declared first (`DoMineEffects`,
  `DoCollectableEffects`; no `Colour` local: the conversion is in both calls).
- **`sizeof` in sizes** (`docs/symptoms/arm64-size-t-arithmetic-shows-sizeof.md`): `size + 2 * sizeof(int)`
  (`CBug::SetField`), `size + sizeof(size)` (`AddCustomFieldData`): the 64-bit add and the zero-extended size kept
  across the call.
- **Statement order** from the line table: `m_buff_size += size` before `m_buff = tmp` (`CBug::AppendData`),
  `SetEngineOn` before `CruiseSpeed` (`TellCarTo*`), `Days`/`if (Days > 7)` before `IncrementStat` (`PassTime`),
  `SkipTimer` before `SkipVehicle` (`SetUpSkip`), `SetStatus` before the flags (`CreateCarForScript`, both
  vehicles), `bb.Init()` right after `required` (`AddIplSlot`: the DWARF inlines `CRect::Init`, not `CRect()`),
  the `default:` group first (`FindPoliceBoatMissionForWantedLevel`).
- **Operand order and test sense:** `ScriptBrainArray[loop]...PedModelOrPedGeneratorIndex ==
  pNewEntity->GetModelIndex()`, `MIN((float)(RsGlobal.screenWidth / 640), ScaleY / 30.0f)`, `1.0f - (Angle /
  (MinAngle - MaxAngle)) * (1.0f - MinSpeed)` (columns 25/37/58), `pVehicle == NULL ? pPed : pVehicle`,
  `if (pSpawnEE->areacode == 0) NULL else pEntryExit`, `(u_native)pData + (u_native)p_Header->pObjectInstances`
  (columns 66/72/94), `Flags |= 2`, and `Camera.h`'s `IsCamTrackScriptRunning`/`IsCamMoveScriptRunning` as
  `CTimer::GetTimeInMilliseconds() <= m_vector...EndTime` (camera.h columns 42/77; only script12 uses them).
- **Per-architecture code:** `CIplStore::LoadIpl`'s binary branch widens the file's header into a malloc'd
  `CIPLFileBinaryHeader` on arm64 (lines 298-312, `free` at 355; armv7's `p_Header` is on line 314), with
  `CIPLFileBinaryHeaderSerialize` (arm64 DWARF, `Arch64Serialize.h:1326`) added to `src/Code/Core/Arch64Serialize.h`.
- **Pointer ids truncated to 32 bits** (new symptom `docs/symptoms/arm64-zero-extended-pointer-id.md`).
- `CorrectAspect`: `float f` (line 54, no location) holds the two dead `OS_Screen*` calls, and `x`'s line multiplies
  `x * widthAdjust` before the screen scale.
- script9 case 1675: the delay sum is `iDelay`'s initialiser (computed before `new`; the add's row is the `new` line,
  as in ours).

**Left (not linking):** `gamelogic` `IsPointWithinLineArea` (the original keeps `C + 1` as a 32-bit value
sign-extended from a `<<32` counter and folds `C + 1 == NumPoints` into a count-down; every ternary spelling tried
widens the counter), `carai` `UpdateCarAI` (a shared `TempAction = 0` tail placed before the DRIVEBY cases),
`pickups` `CPickup::Update` (52/33 instructions only on one side, around lines 842-860 and 1507-1516), `pathfind`
(`RecordNodesInCircle` keeps the count in `w0`; `FindNodeCoorsForScript`, `FindNodeOrientationForCarPlacement`,
`FindNodePairClosestToCoors` compute a node index with `lsr w`/`umaddl` where ours uses `lsr x`/`madd`, likely
`pathfind.h`'s `CNodeAddress` accessors (corrected: the accessors are fine, those functions index `pNodes` directly where the DWARF lists no inlined accessor; `2026-11-04-1955-arm64-control-second-pass.md`); `DoPathSearch`, `LoadPathFindData` (+132 bytes, probably a per-arch
block)), `carctrl` (14 functions).

**Next:** the `CNodeAddress` index shape in `pathfind.h` (it touches carctrl and the car AI too: check every unit
that includes it on both builds), then `LoadPathFindData`'s arm64 block from its line table.
