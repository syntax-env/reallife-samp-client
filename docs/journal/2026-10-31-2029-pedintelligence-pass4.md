# 2026-10-31: PedIntelligence.cpp, fourth pass (chunk #159)

**Done** (stacked on #969, itself on #962)

- `wip/Code/Peds/PedIntelligence.cpp` 190 → 194 of 204:
  - `CPedAcquaintanceScanner::ScanAcquaintanceTypes` matches: the early return gives back the
    `iAcquaintanceScanTypeExclusive` parameter (the original returns its register), not the loop's type; the loop is a
    `while` with the decrement at the end of the body (line 2005, the line table's).
  - `CVehicleScanner::ScanForVehiclesInRange` matches: a logic fix. The closest-vehicle update (lines 527-534) runs for
    every ped in a vehicle; only `ScanForEntitiesInRange` is under the mission-char test (line 523-525).
  - `CPedIntelligence::ProcessStaticCounter` matches: the `> tolerance` test comes after the damage if/else, and the
    tail (counter++, wrap, static counter = 0) is written once per `else`, as the original's line-0 tail says.
  - `CNearbyFireScanner::ScanForNearbyFires` matches with the condition
    `pTask && IsGoToTask(pTask) && pNearestFire && f2 < range² && |dz| < 2.0f` (the 2.0f is on line 2415, ten lines
    after the `if` at 2405: one multi-line condition). It's also the order that doesn't read `vDiff`/`f2` when there's
    no fire.
- `FindClosestAcquaintance`: the loop is a `while` with the decrement at the end (line 1872), and
  `DotProduct(GetForward(), vDiff)` gives the original's `vmul` operand order (idiff 0.497 → 0.508). Still 16 bytes
  short.

**Learned** (with the assertions-enabled compiler's `-print-after-all`, `-debug-only=jump-threading`)

- `FindClosestAcquaintance`'s loop: our `if (bits & flag) b = true;` becomes `select` → `or b, x` early, then GVN's
  `propagateEquality` learns `b` is false in the body (from the guard and from the latch's `or` on the backedge) and
  drops it, so the bit test exits the loop directly (`cbnz`). The original keeps the `or` (`orrs r6, r0`) and tests `b`
  in the latch after the type test. Every shape tried lets GVN fold it: for/while, `!b` first or last, `b |= x`,
  `b = b || x`, `b = x != 0`, `if (b) break;` at the top of the body, the loop in an `else` of the cop test. Only
  `type--; if (b) break;` with no test of `b` at entry keeps the `or` (796 bytes, the original's size), but then a cop
  runs the body once (a logic change), so it isn't used.
- `CInterestingEvents::Add`: the original branches on `(prio < existing) & !expired` (`ands`, replace on zero); ours on
  `(prio >= existing) | expired` (`orrs`, `cmp #1`). All 12 orders of the three `&&` terms and the `!(...)` form keep
  ours (InstCombine canonicalises them alike); the line's columns (29, 44, 65) fit
  `eExistingType==ENone || ((iPriority >= iExistingPriority || ...` but that order is worse (0.88-0.91).
- `TestPedStuck`'s fZ selects: the conditional lifetime cleanup of the `&&`'s second temporary leaves a `cleanup.done`
  block (with the first temporary's `lifetime.end`) that branches on a phi, so the pre-inline SimplifyCFG folds the
  diamond into a `select` with the `cCol.z` load speculated. The original keeps the diamond (if-converted late, `cmp r0,
  #1; ite eq`); its line table (158:7, 159:4 `&&`, 160:31 the load) agrees with the draft's statement shape, so the
  difference is elsewhere. Unsolved.
- `CAttractorScanner::AddEffect`: our second `type != SHELTER` test is folded by EarlyCSE (InstCombine made it the same
  `icmp eq` as the first, inside the region the first branch dominates). The DWARF has one `IsRaining` inline at line
  778; a ternary, `== true`/`== false`, and re-reading the field don't change it.
- The `const int N = GetMaxNum...()` lead: no loop over 16 entries is left among the unit's non-matching functions.
- Symptoms: `docs/symptoms/loop-variable-returned-after-the-loop-changes-lsr.md`,
  `docs/symptoms/test-after-an-if-else-threaded-past-by-its-stores.md`.

**Next**

- `FindClosestAcquaintance` (then `IsScanPermitted` matches by itself): find what keeps GVN from learning `b` is false
  in the body; IR surgery before GVN (an opaque copy of `b` in the latch) would confirm the mechanism.
- `CInterestingEvents::Add`, `TestPedStuck`, `AddEffect`, `ScanForCollisionEvents` as in the draft's first comment.
