# arm64 for Events, Peds and Tasks (batch B1)

## Done

- **Events.h key functions** (#1951, merged): the arm64 DWARF puts every event class's `GetEventPriority` body at
  `Events.h:3532-3612`, outside its class (a definition DIE with its own `DW_AT_decl_line`). AArch64's C++ ABI
  lets an inline function be the key function, 32-bit ARM's doesn't, so on arm64 the 18 classes with no earlier
  out-of-line virtual get weak vtables where they're constructed (and none where nobody constructs them), as in the
  original; armv7 keeps the next out-of-line virtual as key. `Events.o` went from 721/779 to 666/671 matching on
  arm64 (`docs/symptoms/arm64-inline-key-function.md`).
- **`Code/Core/Haptics.h`: `CHaptics` is empty on arm64.** The arm64 original has no TouchSense symbol and no
  `CHaptics` in its DWARF, and `ComputeWillKillPed` still calls `FindPlayerPed(-1)` for the test around
  `CHaptics::PlayEffect` but drops the effect: the original's header was per architecture, so `#if
  defined(__aarch64__)` gives empty inline bodies (B4 owns the header; a small change, said in the PR).
- Code shapes from the DWARF's locals and line table (all still match on armv7):
  - Events.cpp: `CEventPotentialWalkIntoFire::AffectsPed` (the DWARF's `pTaskGoTo`, `vTarget`, `v1`, `v2`
    locals), `CEventSoundQuiet::AffectsPed` (`if (... < 3.0f) return false;` into the shared `return true`),
    `ComputeWillKillPed` (`-=`, `docs/symptoms/arm64-compound-assignment-loads-rhs-first.md`).
  - EmergencyPed `InRange` (`vecToAmbulance` declared at function scope, line 83), Gangs
    `GetWillAttackPlayerWithCops` (out-of-range test first), CopPed constructor (`m_bRoadBlockCop`,
    `m_nAttackTimer`, `m_bRemoveIfNonVisible`: the only order both architectures accept), PedIntelligence
    `CInterestingEvents::Add` (type, entity, start time), TaskPolice `CTaskSimpleArrestPed::ProcessPed`
    (desired heading first, lines 209/210), TaskFlee (`AddTaskSecondaryAttack`, the DWARF's inlined call),
    formation `DistributeDestinations_CoverPoints` (the DWARF's names: `C`, `Point`, `PointDistToTarget`,
    `BestPed` before `BestSuitability`, ...), cover `CalculateHorizontalSize` (`MIN`/`MAX` macros, no inlined
    `CMaths::Min` in the DWARF; X then Y, lines 742-750) and `AddCoverPoint` (a two-iteration loop,
    `docs/symptoms/arm64-two-store-loop.md`), TaskCollisionResponse `SetPlayerPadJolt` (the DWARF's `iFreq`/
    `iLength` locals, `MIN(250.0f, ...)`).

## Learned

- `Serialize` differences in task units are COMDAT copies the linker keeps from `savegame_overlay.o` (they inline
  `AddDataFence` and `ClassSerializeError`, defined there): not the unit's own, ignore them.
- arm64 shows schedule differences armv7 hides (store order, operand load order): the line table's statement
  order, with both architectures checked, picks the source; check armv7 too (the CopPed order that fixed arm64 alone
  broke armv7).

## Left

- Events.cpp: `CEventVehicleCollision::AffectsPed` (float scheduling of the plane distances),
  `CEventPotentialWalkIntoPed::AffectsPed` (the null `GetTaskActiveSimplest` test branches to the epilogue with `x0`
  as the result; the original goes through the shared `mov w0, wzr` block).
- PedType `PoliceDontCareAboutCrimesAgainstPedType` (compare order; five source variants tried), Gangs
  `ChooseGangPedModel` (`madd`/`smaddl` on the group index swapped between the two paths), PedFight
  `SetPedAtomicVisibilityCB` (the original tests `pData` as 32-bit, `cbz w1`), TaskAnims `StartAnim` (register for
  the clump load), TaskCollisionResponse `CTaskComplexWalkRoundObject::CreateFirstSubTask`, TaskPolice
  `CTaskComplexCopInCar::ControlSubTask`, pedplacement, and the bigger units (TaskAttack, TaskGoTo, ...).
