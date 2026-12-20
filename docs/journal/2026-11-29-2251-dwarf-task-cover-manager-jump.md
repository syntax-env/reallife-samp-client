# 2026-11-29: DWARF of cover, TaskThreatResponse, TaskManager, PlayerRelationships, TaskJumpFall, TaskTypes and TaskCarUtils

**Done:** these seven `Code/Task` units' locals, scopes and inlined calls now agree with the original's DWARF.
Bytes are unchanged on armv7 and arm64.

- `cover.cpp` (6 to 0): `CCover::Update` now reads as the DWARF lays it out. `pVeh`/`pObj` are declared before
  their pool loops. The building scan runs inside `if (!FindPlayerVehicle(-1, false))`, with `const` bounds
  `Left`..`Top` and `nLeft`..`nTop` (`MAX`/`MIN` of one `Floor` each) and `int32` `X`/`Y`. It walks a `CPtrList &List`
  with `while (pNode)` and adds the building through `new CPtrNodeDoubleLink` and `Add`.
  `ShouldThisBuildingHaveItsCoverPointsCreated` uses `CEntity::GetBoundRadius`. `FindCoordinatesCoverPoint` nests
  each case's work in `if (pObj)` / `if (pVeh)`, and uses `CModelInfo::GetColModel` once per argument. The final
  compare is written `>=` with the arms swapped. That is the spelling that keeps the bytes with the nested
  block, but it is **unconfirmed** as the original's text.
- `TaskThreatResponse.cpp` (7 to 0): `vDir.FromSubtract` and `fDesiredHeading`, `pReturnTask`, `f2` holding the
  magnitude, `const UINT8 iDir`.
- `TaskManager.cpp` (6 to 1) and `PlayerRelationships.cpp` (4 to 1): loop counters declared at function scope,
  and early returns where the DWARF has the locals at function scope (`SetNextSubTask`, `ParentsControlChildren`,
  `RecordRelationshipWithPlayer`).
- `TaskJumpFall.cpp` (4 to 0): `fMinJumpSpeed`, `fAlphaTarget` and both `vol`s start with their default value and
  are reassigned in an `if`, as their location lists' leading constants say. The jump case of
  `CTaskComplexJump::CreateSubTask` doesn't name the new task.
- `TaskTypes.cpp` (2 to 0): `ComputeTaskCategory`'s flags are initialised to `false`, and `IsFleePedTask` declares
  the unused `bReturnValue`.
- `TaskCarUtils.cpp` (8 to 7): `MakeUndraggedPassengerPedsLeaveCar`'s counter is declared at function scope.

**Learned:** `CCarEnterExit::SetPedInCarDirect` keeps the passenger in a register across calls, but the original
DWARF has no local for it, so I couldn't say what it was in the source. `IsCarDoorInUse`'s `const int` door flags
are set by a switch with no inlined record. That looks like a macro or helper I haven't found.

**Next:** location lists in TaskCarUtils (`iTargetDoor`, `iOffsetType`, `bTestBuildings`) and
`CTaskManager::ManageTasks`'s `iAttempts`. `CPlayerRelationshipRecorder::AddRelationship`'s `i` ends at 16 in the
original.
