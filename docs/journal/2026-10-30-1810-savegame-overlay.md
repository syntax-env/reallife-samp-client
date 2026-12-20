# 2026-10-30: savegame_overlay.cpp drafted in wip (#152)

## Done

- `Code/SaveLoad/savegame_overlay.cpp` drafted from scratch as `wip/Code/SaveLoad/savegame_overlay.cpp`: 325 of its
  337 functions match. All 122 functions of the `.cpp` match, in source order, with the original's globals
  (`SaveAnyway = true`, `DataFence = 0x4000`, `ShowSaveLog`), the static `dupPos[23]` table (its values read off the
  global constructor) and `.bss` in the original's order. The other 215 are COMDAT copies from task headers that the
  unit emits through `CTask::CreateTask`: the `CreateTask` bodies of about 150 task classes, the
  `CTaskSimpleHitFrom*`/`HailTaxi`/`Chat`/`Detonate`/`Abseil` inline virtuals and the members of 6
  `CTaskComplexSeekEntity<T>` instances.
- Left: `CTaskComplexSeekEntity<T>::CreateNextSubTask` and `::ControlSubTask` for the 6 instances (12 functions,
  4 bytes short each, see the draft's first comment). They're COMDATs this unit wins in the link, so the unit stays in
  `wip/` until they match.
- Two FAKEMATCHes (the cleanup issues couldn't be created from this session: their text is in the pull request):
  `PassengerNumber` declared before `PassengerFound` in `CPools::SaveVehiclePool`, and an unhandled first case label
  in `CTask::CreateTask`'s switch.
- Header changes (all additions; `make` stays identical, every `src/` unit including them matches as before):
  - Task headers: in-class `CreateTask()` bodies in `TaskAnims.h`, `TaskAttack.h`, `TaskBasic.h`, `TaskCar.h`,
    `TaskCarAccessories.h`, `TaskCollisionResponse.h`, `TaskEmergencyServices.h`, `TaskFlee.h`, `TaskGangs.h`,
    `TaskGoTo.h`, `TaskJumpFall.h`, `TaskPartner.h`, `TaskPlayer.h`, `TaskSecondary.h`, `TaskSeekEntity.h`,
    `TaskThreatResponse.h`; the macro-made `TaskAnims.h` classes (`HitFrom*`, `HailTaxi`, `Chat`...) entirely inline;
    `CTaskComplexSeekEntity<T>`'s member bodies (out-of-class template definitions); new classes
    `CTaskSimpleFinishBrain`, `CTaskComplexTreatAccident`, `CTaskComplexExtinguishFireOnFoot`. `TaskPartner.cpp` lost its
    out-of-class `CTaskSimpleChat` constructor (now in-class in `TaskAnims.h`).
  - `GetPoolPed`/`GetPoolVehicle`/`GetPoolObj` are declared per task header, next to the existing `GettPool*Ref`
    declarations. Entity loads cast `(CEntity *)GetPoolVehicle(slot)`, so the headers don't need `Vehicle.h`.
  - New `src/Code/Core/Arch64Serialize.h` (`sRadarTraceSerialize`); `Save`/`Load` declarations in `onsctime.h`,
    `PedTaskRecord.h`, `2DEffect.h`; friends (`CRadar` in `CGenericGameStorage`, `CPedGroups` in `CPedGroup`,
    `CPostEffectsSaveStructure` in `CPostEffects`); an inline `CAEScriptAudioEntity::GetMissionSettings`;
    `CCarCtrl::bAllowEmergencyServicesToBeCreated`; `CAccident` constructors.
- How: a skeleton with every function stubbed in source order (from `tools/defsites.py`, with `// line N` markers),
  then 8 helper agents on ranges of the `.cpp` and 4 on the task headers, merged by marker with a script; 3 more for
  the leftovers.

## Learned

- The save code has two idioms: most `Save`/`Load` functions call `CGenericGameStorage::SaveDataToWorkBuffer` directly;
  task, ped-intelligence, script and brief code adds `if (UseDataFence) AddDataFence();` (or `ReadDataFence`) before
  each one, a macro on one line. The fence must come before the loaded local's declaration (new symptom file), which
  also decides a stack-protected function's prologue.
- Pass `sizeof(T)` to the save templates, not the size local that was saved first (new symptom file).
- The original has real bugs, reproduced: `CTaskComplexFleeAnyMeans::CreateTask` leaves out an argument (every
  argument shifts, the last from a default argument; new symptom file); `CTaskComplexCarDriveWander` passes the driving
  style as the cruise speed; `CTaskComplexGoToCarDoorAndStandStill` swaps a distance and a time; `CPedGroups` saves
  half of `ScriptReferenceIndex`; `CPedScriptedTaskRecord::Load` drops the task it creates.
- `CTask::CreateTask` (8620 bytes, ~170 cases) only formed the original's shared tails with an extra unhandled case
  label: BranchFolder's 150-predecessor limit (new symptom file).
- `Status` 9 is set on the player's remote vehicle in `LoadVehiclePool`: `Entity.h`'s `STATUS_PLAYER_REMOTE` (8) and
  `STATUS_PLAYER_DISABLED` (9) names are probably swapped. **Unconfirmed**; check another user of the status.
- The header check (`tools/dwarf2h.py --check-src`) fails on any header that includes `SArray.h` (`<new>` breaks in the
  harness): `TaskSeekEntity.h` uses a dependent-name helper (`TSeekEntityLate`) instead of including `PedGroup.h` and
  `TaskBasic.h` (which would also be an include cycle).

## Next

- The 12 `CTaskComplexSeekEntity<T>` leftovers (`cbz` against `cmp #0; beq`; docs/symptoms/
  cmp-beq-instead-of-cbz-from-a-debug-value.md), then move the unit to `src/`.
- The two FAKEMATCHes.
