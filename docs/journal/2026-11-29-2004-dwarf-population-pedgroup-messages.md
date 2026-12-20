# 2026-11-29: DWARF pass over Population, PedGroup and messages

**Done.** Made the debug info of `Code/Peds/Population.cpp`, `Code/Peds/PedGroup.cpp` and `Code/Text/messages.cpp`
say what the original's says, bytes unchanged (`tools/dwcmp.py ... --types --scopes --loclists`: 28 to 12, 27 to
10 and 15 to 2 flagged functions; `--inlined`: 25 to 9, 5 to 5, 11 to 1):

- Locals the original names and we spelled inline: `pModelInfo` in `IsMale`/`IsFemale`/`CanJeerAtStripper`/
  `CanSolicitPlayerInCar` (which also fixes the inlined copies in `ChooseCivilianOccupation*`), `pDummyObject` and
  `vecTargetObject` in `ManageDummy` (and its inlined copies), `pedType` and an inner `pPed` in
  `AddPedAtAttractor`, `Speed, Result` on one line in `PedCreationDistMultiplier`, `cabbie` (an `int32`), `C` in
  `CLoadedCarGroup::Clear` (a loop that becomes the memset).
- Unused locals the DWARF lists with no location: `StringLength` and `TestString[800]` in ten `CMessages::Add*`
  functions.
- Loop counters at function scope (`int i; for (i = 0; ...)`) where the original's `i` is at depth 0: eleven
  `PedGroup.cpp` functions, three `CMessages` ones.
- Early returns where the original's locals sit at function scope after the test (`if (pThreatPed == NULL) {
  return NULL; }`, as `ComputeFleePedResponse` already had): four `CGroupEventHandler::Compute*Response`
  functions and `CPedGroupIntelligence::AddEvent`; `if (GetRwObject() == NULL) { continue; }` in the three
  `CPedGroupPlacer::Place*Group` loops; the line gaps fit both.
- Declaration order (`TestRoomForDummyObject`, `FindDistanceToNearestPedOfType`, `RemoveAllRandomPeds`), and
  `CModelInfo::GetColModel(i)` where the original inlines it.

**Learned.** Inlined calls that leave no instructions aren't in the DWARF, so `calls-extra:` for a getter whose
load was CSE'd into an earlier one (`CPedGroupIntelligence::Process`'s `GetMember`) can be a false alarm: the
original reloads from the membership at those lines, so it does call something there.

**Next.** What's left in these units is location lists (`bCanSeeZerothGangMember` with no location at all,
`PlaceGroup`'s `b`) and declaration orders on one line, which follow the order of each local's first `DBG_VALUE`
in the code rather than the source.
