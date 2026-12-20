# 2026-10-28: PedIntelligence.cpp, second pass (chunk #159)

## Done

- `wip/Code/Peds/PedIntelligence.cpp` grew from 78 to 153 compiled functions. 133 of them match, up from 66, about
  14 KB of the unit's 35 KB. The count includes the inline event classes' members that the unit emits. The draft's
  first comment lists what isn't drafted yet and what differs. wipcheck: 67 functions gained, no other draft lost one.
- Matching in this pass:
  - The scanners:
    - `CEntityScanner`: constructor, destructor, and the three `ScanFor*InRange` wrappers (their tail calls now
      resolve);
    - `CAttractorScanner`: `GetNearestAttractorInRange`, `GetNearestPedNotUsingAttractor` and
      `GetClosestAttractorOfType`;
    - `CBuildingPotentialCollisionScanner`'s empty scan;
    - `CPedAcquaintanceScanner`: `ScanForPedAcquaintanceEvents`, `AddAcquaintanceEvent`, `CanJoinLARiot` and
      `SetTimer`;
    - `CSexyPedScanner::IsScanPermitted`.
  - The decision makers:
    - `CDecision`: `Add`, `From` and `MakeDecision`;
    - `CDecisionMakerTypes`: `RemoveDecisionMaker`, `CopyDecisionMaker` and `FlushDecisionMakerEventResponse`;
    - the file loader: `GetPedDMName`, `GetGrpDMName`, `ReStart` and `UnloadDecisionMaker`.
  - `CMentalState::Process`.
  - `CPedIntelligence`'s destructor, `TestForStealthKill`, `LookAtInterestingEntities` and
    `SortAndStaggerAllPedsEventScannerTimers`.
  - `CInterestingEvents`: `GetInterestingEvent`, `InvalidateEvent` and `InvalidateNonVisibleEvents`.
  - The unit's static constants, with values from the piece's `.data`/`.rodata`, and `g_InterestingEvents`.
- Drafted but not matching:
  - `CEntityScanner::ScanForEntitiesInRange` (same size; the y loop's back edge);
  - `CAttractorScanner::ScanForAttractorsInRange` (it inlines the unsolved `Clear`), `AddEffect` and
    `ScanForAttractorsInPtrList`;
  - `CPedAcquaintanceScanner::IsScanPermitted` and `ScanAcquaintanceTypes`;
  - `ProcessStaticCounter`;
  - the four-argument `LoadDecisionMaker`. Our `CDecisionMaker` constructor is inlined there; the original calls it.
- No FAKEMATCHes. Every new local is in the DWARF (`tools/locals.py`).
- Headers:
  - `src/Code/Peds/PedIntelligence.h`:
    - in-class `CDecision::operator=`. As an out-of-class `inline` definition it raised the inline threshold, and
      `AddDecisionMaker` inlined it where the original calls it;
    - inline `CDecisionMaker::FlushDecision` and `AddEventResponse`;
    - inline `CDecisionSimple` constructor and destructor;
    - inline empty destructors for the scanners, `CMentalState` and `CCollisionEventScanner`. The original's
      `CEventScanner` and `CPedIntelligence` destructors call none of them;
    - friends `CPedIntelligence` in the scanners. `SortAndStaggerAllPedsEventScannerTimers` reads their timers
      directly; the DWARF shows no `GetTimer` inlined.
  - `src/Code/Event/Events.h`: inline constructors and destructors for `CEventAcquaintancePedRespect`, `Like` and
    `Dislike`, and for `CEventScriptedAttractor`.
  - `src/Code/Renderer/2DEffect.h`: `CEffectUserList::IsUserModel` and `IsUserType`, rebuilt from their inlined copies.
  - `src/Code/Task/TaskTimer.h`: inline `CTickCounter` constructor and destructor.
  - 548/548 headers pass `--check-src`. 89/89 vtables match for the touched headers.

## Learned

- The `-1`/`-2` decision-maker types select the default ped/player decision makers. `-1` picks the mission or random
  one from `CharCreatedBy`.
- `CDecision::MakeDecision` tests the task against -1 before the three reject types. Only that order matches.
- `CEntityScanner`'s constructor sets the scan period last. The zero stores merge into one block.
- `CDecisionMakerTypes`' constructor is a weak inline. script.o's copy is the one kept, and this unit calls it.

## Next

- The big remaining functions:
  - `CCollisionEventScanner::ScanForCollisionEvents`, `CPedStuckChecker::TestPedStuck`;
  - `LoadDecisionMaker(name, decisionMaker)`, `CEventScanner::ScanForEvents`;
  - `CInterestingEvents::ScanForNearbyEntities` and `Add`;
  - `FindClosestAcquaintance`;
  - the three potential-collision scanners, `ScanForSexyPedEvents`, `ScanForNearbyFires`.
- The constructors: `CPedIntelligence`, `CEventScanner`, `CAttractorScanner` and `CInterestingEvents`. They need the
  members' inline constructors.
- The decision-maker name tables, then moving the statics to where the original defines them (data order).
