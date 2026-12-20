# PedIntelligence.cpp: every function drafted (chunk #159)

## Done

- Drafted the functions `wip/Code/Peds/PedIntelligence.cpp` still lacked, from the binary (helper agents on
  whole-file copies). Matching: `CInterestingEvents`' constructor and `ScanForNearbyEntities`, the two-argument
  `CDecisionMakerTypesFileLoader::LoadDecisionMaker` (with the `ms_ped_DM_Names`/`ms_grp_DM_Names` tables, which
  put `.data` at the original's offsets) and `CEventScanner::ScanForEvents`. `// NONMATCHING`, logic checked:
  `CPedStuckChecker::TestPedStuck` (idiff 0.86), `CPedAcquaintanceScanner::FindClosestAcquaintance` (0.50) and
  `CCollisionEventScanner::ScanForCollisionEvents` (0.965, only the player's fHitSpeed chain left).
- The inline event classes' members the unit emits now come out: `CEventScriptedAttractor`,
  `CEventPedCollisionWithPlayer` and `CEventPlayerCollisionWithPed` got inline destructors (and the latter two
  inline constructors), as the original's weak copies and inlined constructors show.
- `FindClosestAcquaintance` moved before `ScanAcquaintanceTypes` (its DWARF line 1817 against 1940): our function
  order now equals the original's.
- 160/178 matching before, 184/204 after (`funcdiff -q`).

## Learned

- `CCollisionEventScanner::ms_fMinVelToDamagePedSqr` and `ms_fTrailerMinVelToDamagePedSqr` are `0.05f * 0.05f`
  (0x3b23d70b), not `0.0025f` (0x3b23d70a): a value bug in the draft's data, fixed.
- `CPedAcquaintanceScanner::FindClosestAcquaintance` passes a five-element response array to `HasResponse` with
  only four elements set (HATE, DISLIKE, RESPECT, IGNORE): an original bug the PC port needs to fix (commented).
- `CPedStuckChecker::TestPedStuck`'s "solution 1" test `(fZ2 < 5001 || fZ1 < fZ2)` is always true except for NaN
  (kept as the original has it).
- `ScanForCollisionEvents` plays the bump/door sounds only when the player's `m_pClothes->GetIsWearingBalaclava()`
  returns true; that's what the binary does.

## Next

- The three NONMATCHING drafts, the older leftovers in the first comment, and the data order.
