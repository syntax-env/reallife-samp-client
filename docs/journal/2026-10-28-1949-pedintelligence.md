# 2026-10-28: PedIntelligence.cpp, first pass (chunk #159)

## Done

- `wip/Code/Peds/PedIntelligence.cpp` started, in the original's source order (definition lines from
  `tools/defsites.py`). funcdiff counts 66 of its 78 compiled functions as matching, about 5.5 KB of the unit's
  35 KB. The unit has 172 functions; the draft's first comment lists what isn't drafted yet and what differs.
- Matching:
  - `CEntityScanner::Clear` and the `GetClosest*InRange` accessors;
  - `CDecision`: the constructor, `SetDefault`, `Set` and `HasResponse`;
  - `CDecisionSimple`: `SetDefault`, `Set` and `MakeDecision`;
  - `CDecisionMakerTypes`: `LoadEventIndices`, both `MakeDecision`s and `AddDecisionMaker`;
  - `CPedIntelligence`:
    - the decision-maker and range setters, `IsInHearingRange` and both `IsInSeeingRange`s,
      `CanSeeEntityWithLights`;
    - the `AddTask*` functions, `FindTaskByType` and every `GetTask*` getter, `GetUsingParachute`;
    - `SetTaskDuckSecondary`, `ClearTaskDuckSecondary`, `ClearTasks`;
    - `ProcessFirst`, `Process`, `ProcessAfterProcCol`, `ProcessEventHandler`;
    - `IsThreatenedBy`, `Respects`, `IsInACarOrEnteringOne`, `IsPedGoingSomewhereOnFoot`, `GetMoveStateFromGoToTask`,
      `RecordEventForScript`, `IsPedGoingForCarDoor`;
    - the interesting-entity functions except `LookAtInterestingEntities`;
    - the pool `operator new`/`delete`s.
  - The `LIGHT_AI_*` and `STEALTH_KILL_RANGE` globals, with values from the piece's `.data`.
- Drafted but not matching:
  - The three `ScanFor*InRange` wrappers differ only in their tail call's encoding (a `b.w` to an external symbol
    in our object). They should match once `CEntityScanner::ScanForEntitiesInRange` is drafted (**unconfirmed**).
  - `CAttractorScanner::Clear` doesn't match, and neither do `CEventScanner::Clear` and `FlushIntelligence`, which
    inline it. The original stores `25.0f` into most of `m_minDistanceSquared`, and `ms_fSearchDistance` squared
    into `[4]` and `[7]`. The source shape isn't known.
  - Branch layout or register differences:
    - `IsFriendlyWith` and `AreFriends`;
    - `FindRespectedFriendInInformRange`;
    - `FlushImmediately`;
    - `ProcessAfterPreRender`;
    - `CDecisionMakerTypes::HasResponse` (same size).
- No FAKEMATCHes. `AddTaskPrimaryMaybeInGroup` first matched with a hoisted `IsPlayer()` local that the DWARF
  doesn't have. Writing the condition as `!m_pPed->IsPlayer() && pPedGroup` matches without it.
- Headers:
  - `src/Code/Peds/PedIntelligence.h`:
    - the inline `CDecisionMaker::MakeDecision` and `HasResponse`, from the DWARF and their inlined copies;
    - `CEntityScanner::Clear` made public: `CPedIntelligence::FlushIntelligence` calls it;
    - friends `CDecisionMaker` in `CDecision`, `CDecisionMakerTypes` in `CDecisionMaker` and `CPedIntelligence`
      (friends aren't in the DWARF).
  - `src/Code/Peds/PedGroup.h`: a friend `CDecisionMakerTypes` in `CPedGroup`, which reads `m_intelligence`.
  - `src/Code/Task/TaskSecondary.h`: the inline `CTaskSimpleDuck::GetControlType`.
  - wipcheck shows no draft lost a match. 548/548 headers pass `--check-src`. 18/18 vtables match.

## Learned

- `RecordEventForScript`: event type 0 always records, whatever its priority. Type 32 never records. The original
  stores the type before the priority, and only that store order matches.
- `CDecision::SetDefault` sets the tasks to -1, not `TASK_NONE`, even though `HasResponse` tests against
  `TASK_NONE`.
- `CDecision::Set` converts each probability to `uint32` separately before summing (`vcvt.u32` per term), so `fSum`
  is an integer despite its name.
- Ped flag indices: `src/Code/Peds/Ped.h` and the DWARF reference count the flags one apart around index 110.
  Check which bit a name compiles to, not its position in the list.

## Next

- Draft the large functions:
  - `CCollisionEventScanner::ScanForCollisionEvents`, `CPedStuckChecker::TestPedStuck`,
    `CEntityScanner::ScanForEntitiesInRange`;
  - `CDecisionMakerTypesFileLoader::LoadDecisionMaker`;
  - `CAttractorScanner::ScanForAttractorsInRange`, `CEventScanner::ScanForEvents`.
- Then the potential-collision scanners and the acquaintance scanners, `CInterestingEvents`, the constructor and
  destructor, and the static data and initialiser.
