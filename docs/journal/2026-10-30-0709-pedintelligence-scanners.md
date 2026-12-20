# 2026-10-30: PedIntelligence scanners and constructors (#159)

## Done

- `wip/Code/Peds/PedIntelligence.cpp`: 133/153 → 149/169 matching. Newly drafted and matching:
  `CVehiclePotentialCollisionScanner::ScanForVehiclePotentialCollisionEvents`,
  `CPedPotentialCollisionScanner::ScanForPedPotentialCollisionEvents`,
  `CObjectPotentialCollisionScanner::ScanForObjectPotentialCollisionEvents`, `CSexyPedScanner::ScanForSexyPedEvents`,
  `CVehicleThreatScanner::ScanForVehicleThreatEvents` (empty), the `CAttractorScanner`, `CEventScanner`,
  `CPedIntelligence` constructors and `CInterestingEvents`' destructor. Fixed drafts: `CAttractorScanner::Clear` (and
  the three functions inlining it) and `ScanForAttractorsInRange`.
- Drafted, not matching yet (same size): `CNearbyFireScanner::ScanForNearbyFires`, `CInterestingEvents::Add`,
  `CEventScanner::ScanForEventsNow` (tail-call encoding only). The draft's first comment lists what's left.
- `PedIntelligence.h`: the scanner constructors (`CVehicleScanner`, `CPedScanner`, `CObjectScanner`, the
  potential-collision, sexy-ped, fire and acquaintance scanners, `CCollisionEventScanner`) are now in-class bodies.
  `CMentalState`'s constructor is an `inline` definition in the `.cpp` (the DWARF puts its lines at 776-780 there).
- No FAKEMATCH. `make` is identical.

## Learned

- `CAttractorScanner::Clear`'s odd stores (25.0f everywhere but [4] and [7]) are
  `(i == QT_SHELTER || i == QT_SCRIPTED) ? ms_fSearchDistance * ms_fSearchDistance : 5.0f * 5.0f`, unrolled: shelters
  and scripted attractors are searched over the full distance, the rest over 5 m.
- Constructor lines at column 3 are mem-initializer entries, and writing them as such fixed three constructors'
  store scheduling at once (`docs/symptoms/constructor-lines-indented-like-init-list.md`).
- A definition DIE with only `DW_AT_specification` (no `decl_line`) means an in-class definition; declared-only
  constructors get called instead of inlined (`docs/symptoms/constructor-called-not-inlined.md`).
- `ScanForEvents` and `ScanForEventsNow` pass undef for `ScanForVehiclePotentialCollisionEvents`' unused
  `ppNearbyVehicles`/`iMaxNumVehicles` (dead-argument elimination, `argument-left-unset-at-a-call.md`), so the
  source passes something; `pPedIntelligence->GetNearbyVehicles(), 16` is a guess.
- `CPedPotentialCollisionScanner`'s "other ped is faster" test adds 0.25f to the other ped's squared planar speed
  (line 1121, column 59); `CMaths::Eq(fOtherPedVel, 0.0f, fSmallVelAmountSqr)` then loses its `Abs` (the operand is a
  sum of squares). `fSmallVelAmountSqr`/`fTooCloseToQuitDistSqr` sit at function scope in the DWARF, so they're
  written as function-scope `static const` (**unconfirmed** that they were static).

## Next

- `ScanForNearbyFires` and `Add`: both are block-layout differences that no statement shape tried changed; try the
  IR block-order experiment (`-S -emit-llvm`, move blocks, `tools/cc.sh --c ... -Xclang -disable-llvm-passes`).
- `CEventScanner::ScanForEvents` (960 bytes; inlines `ScanForPedAcquaintanceEvents`), `FindClosestAcquaintance`,
  `CInterestingEvents`' constructor (one priority/duration assignment per line 5473-5530) and
  `ScanForNearbyEntities` are the medium-sized ones left.
