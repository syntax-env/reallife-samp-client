# 2026-10-31: PedIntelligence.cpp, the friend loop and the attractor test (chunk #159)

**Done**

- `wip/Code/Peds/PedIntelligence.cpp` 188 → 190 of 204 (stacked on #962):
  - `FindRespectedFriendInInformRange` matches with `const int N = GetMaxNumPedsInRange();` and
    `while (i < N && i < m_iMaxNumFriendsToInform)` (no flag in the condition, the columns' shape). The getter is now
    inline in `src/Code/Peds/PedIntelligence.h`, returning `CEntityScanner::MAX_NUM_ENTITIES`, an anonymous enum the
    unit's DWARF has inside `CEntityScanner` (PedIntelligence.h line 94; also used for `m_entities`' size).
  - `CAttractorScanner::ScanForAttractorsInPtrList` matches with `if (!pEntity->GetIsStatic() || ...bHasExploded)`.
- `IsScanPermitted` now differs only in its tail call's offset, which needs `FindClosestAcquaintance` (-16 bytes) and
  `ScanAcquaintanceTypes` (+36) between them to match.

**Learned** (with the assertions-enabled compiler's traces, `-print-after-all -filter-print-funcs`, `-debug-only=
jump-threading,loop-rotate`)

- The friend loop: the `!flag && i < N` `and i1` is already in the header after the first SimplifyCFG (it folds the
  `i < N` block into the flag block). Without the flag and with `N = 16`, the same SimplifyCFG (before SROA) folds the
  header's `load i; icmp` into the latch (`FoldBranchToCommonDest` allows one bonus instruction), so the loop loses its
  header test and is rotated (176 bytes). The original keeps the header test at entry and has the not-friend latch's
  threaded copy: both come from the inner loop that LoopSimplify splits off (the break's cleanup switch makes the
  latch exiting, so LoopRotate leaves the outer loop alone and rotates the inner one). A bound the frontend loads
  (`load i; load N; icmp`: two bonus instructions) keeps the header; `int N = 16` matched but the DWARF says
  `const int`, so the bound comes from a call: the getter declared next to `GetNearbyPeds()` in the reference header.
  Inlined calls that leave no code leave no DWARF either, so nothing else showed it.
- The attractor test's `ands`: a `const bool` local for `GetIsStatic()` matched first and showed the mechanism in the
  final IR (`%brmerge = or i1` of both tests: ISel splits it, the `and` lands apart from its compare, MachineSink and
  the peephole make `ands`); the DWARF has no such local, and calling the getter first in the `||` does the same.
- Symptoms: `docs/symptoms/loop-bound-local-from-an-inline-getter-keeps-the-header.md`,
  `docs/symptoms/inline-bool-call-first-in-an-or-gives-ands.md`.

**Next**

- `FindClosestAcquaintance` and `ScanAcquaintanceTypes` (then `IsScanPermitted` follows). Other loops over nearby
  peds/vehicles with a literal 16 may be `GetMaxNumPedsInRange()`/`GetMaxNumVehiclesInRange()` or
  `MAX_NUM_ENTITIES` (untested: the matching ones were left alone).
