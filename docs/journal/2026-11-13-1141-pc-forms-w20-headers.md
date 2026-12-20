# 2026-11-13: PC forms in the game headers (#2427, #2413, #2411, wave 20)

## Done

Decided every header form the PC repo's hd1 audit (`docs/journal/2026-11-12-1824-hd1-header-audit-against-android.md`
there) and its dc6/#1946 sweeps flagged, from Android's binary: each PC form was put into Android's headers, both
builds (`make`, `make ARCH=arm64`) stayed identical with all of them at once, and `tools/dwcmp.py -a --types
--inlined --scopes` over every recompiled object (266) was compared with the run before the change.

- **Adopted (same bytes on both builds, DWARF unchanged, line table in favour where it says anything):**
  `CColPoint::SetPosition`/`SetNormal(float, float, float)` and `CPhysical::SetCentreOfMass(float, float, float)` as
  `m_vec = CVector(x, y, z)` (the stores' columns, ColPoint.h:75:62, 79:58 and Physical.h:184:61, are that `=` at one
  tab's indent; the per-member form puts it two columns right); `CEntryInfoNode(CRepeatSector *, ...)` storing the
  sector first (`CPhysical::Add`'s rows: the sector's store at EntryInfoNode.h:31:141, the list's at :160);
  `CPlaceable::GetRight`/`GetForward` as an `if` and two returns (the test, `if(m_pMat)`, at 184:5 and each matrix
  return at :10 on the next line: tabs, seven lines per function); `CEventHandlerHistory()` with an initialiser list
  (its stores at EventHandler.h:21:7, an initialiser's column, not an `=`'s); `CCheat::ClearVehiclePopulationCheats`
  testing `m_aCheatsActive[]` first (load at cheat.h:330:7, `&&` at :41); `CTaskComplexSequence::SetCanBeEmptied`
  testing the ref count first (#2411; load at TaskBasic.h:2189:15); `CTaskComplexSignalAtPed::Clone` passing
  `m_initialPause` (Android's constructor drops the argument, so no load; the two loads' columns, TaskGangs.h:527:79
  and :103, are `len("m_pPed, m_initialPause, ")` apart); `CTaskComplexBeCop::Clone` as `pClone = NULL; if (...)
  pClone = ...` (the `if` on its own line 150, the call on 152, `pClone` declared on 149); and, with no line-table
  evidence either way, `GetIsUpgrade` without `!= 0`, `GetFlag`, `GetHitFallFlagSet`, `IsInCurrentArea`,
  `IsInArea` (#2413) and `CPad::IsDisabled` (#2413) with `? true : false`, `IsCompDamageModelAvailable` as the bare
  `&`, `SetTargetRadius` with the argument first and `CLinkList::InsertSorted` without the early return.
- **Neither form:** `CTaskSimpleUninterruptable::MakeAbortable` is `if (ABORT_PRIORITY_IMMEDIATE == iPriority) return
  true; return false;` in Android's original: its out-of-line copy returns on the closing brace's row (117:5, which
  only several `return`s give; one `return`, `?:` or not, puts the `bx lr` on the `return`) and compares at column 37,
  the `==` of `if(ABORT_PRIORITY_IMMEDIATE == iPriority)` at eight spaces. Same bytes as both other forms.
- **Kept Android's:** `CEntity::TreatAsPlayerForCollisions` (PC's `GetStatus()` adds an inlined `CEntity::GetStatus`
  to five units' DWARF, Automobile, Bike, Physical, Vehicle and World, which the original's copies don't have); every
  return type (`CVisibilityPlugins::Insert*`, `AreFriends`, `IsMessageBeingDisplayed`, `CanPlayerStartAGangWarHere`,
  `IsPlayerUse2PlayerControls`, `PedIsInvolvedInConversation` are `bool` in Android's DWARF, `UsesSiren` `Bool8`) and
  member type (the bits of `CEventKnockOffBike`, `CTaskSimpleAnim` and `CTaskComplexPlayHandSignalAnim` are `uint8`,
  `CText::LanguageCode` is `Char`): the DWARF decides. `CEntryInfoNode`'s `m_pPrevious = NULL` stays in Android's
  constructor (stored on the constructor's line in `CPhysical::Add`; PC stores it in `Add`). `CRect::DoesIntersect`
  already had PC's form.

## Learned

- Inline header one-liners' columns decide many `?:`/`if`/assignment questions once the original's indentation is
  known: most game headers indent with tabs (one column each), TaskBasic.h's with spaces. A store's row is its `=`
  (or an initialiser's member name), a load's the member name, a compare its operator.
- An out-of-line copy's `bx lr` row tells one `return` (the `return`'s row) from several (the closing brace's).

## Next

- `IsInCurrentArea`'s rows (Entity.h:419:5 load, :19 compare) also fit `if(m_areaCode == CGame::currArea || ...)`
  with two returns in an out-of-class definition; not followed up (same bytes either way).
