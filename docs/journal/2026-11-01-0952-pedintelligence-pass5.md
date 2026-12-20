# 2026-11-01: PedIntelligence.cpp, fifth pass (chunk #159)

**Done**

- `wip/Code/Peds/PedIntelligence.cpp` 194 → 198 of 204 (clang.exe):
  - `CPedIntelligence::FlushImmediately` matches: the original reuses `pTask` for the hold and facial tasks
    (`pTask = GetTaskHold(true); CTask *pTaskHold = NULL; ...`). The three tests have identical columns (11, 21, 34,
    5), and the DWARF declares `pTaskHold` and `pTaskFacial` one line after their getters' inlined calls.
  - `CPedIntelligence::ProcessAfterPreRender` matches: `fxMat.pos` is copied component by component (line 4835's `=`
    at column 16 and `.x` at 31: `fxMat.pos.x = newOffsetPos.x;`), and the RwObject comes from `GetRwObject()` (an
    inline the DWARF has).
  - `CAttractorScanner::AddEffect` matches: `(CWeather::IsRaining() && iEffectType == QT_SHELTER) ||
    (!CWeather::IsRaining() && iEffectType != QT_SHELTER)`; the `&&` columns (28, 85) fit this order only.
  - `CInterestingEvents::Add` matches: `if (!m_bIsActive || !pEntity)` (the `||` at column 18) gives the `ands`;
    the replace test is `eExistingType == ENone || ((iPriority >= iExistingPriority || bDurationExpired) &&
    bCanAddNewEventOfType && !bLookingAtThisEvent)` (columns 29, 44, 65), and the loop's locals aren't `const` (the
    DWARF's types; the column of line 5768's `>` also says `bool bDurationExpired = ...`).
  - `CPedStuckChecker::TestPedStuck` 1996 → 1976 bytes (original 1972): `fZ1 > pPed->GetPosition().z - 1.0f` written
    first in the nPlaceOnGround = 1 test, so the expression is computed once and reused by the `fZ2` test (its
    columns, 38 and 40, come before the 5000 test's 59). Left: the two fZ selects.
  - `ScanForCollisionEvents`: the balaclava test is `GetIsTypeBuilding() || GetIsTypeObject()` (the `||` at column
    73 is 42 characters after the `(`: the building call), 0.965 → 0.966; `nForceStep` declared as the DWARF has it.
  - `FindClosestAcquaintance`: the riot calls lose their `== true` (line 1874's `&&` sits right after
    `LaRiotsActiveHere()`, column 72); no change in bytes.
- The draft's first comment says what's left: TestPedStuck's selects, FindClosestAcquaintance's loop,
  ScanForCollisionEvents' fHitSpeed chain, two tail-call encodings.

**Learned**

- Symptoms: `docs/symptoms/successive-getter-tests-through-one-reused-local.md`,
  `docs/symptoms/call-first-in-each-and-keeps-a-repeated-compare.md`,
  `docs/symptoms/term-written-first-is-reused-by-a-later-else-if.md`; the member case added to
  `docs/symptoms/inline-bool-call-first-in-an-or-gives-ands.md`.
- `FindClosestAcquaintance`: more loop shapes tried (`while (!b)` with the type test as a break before or after the
  decrement, `if (!b) do ... while (type-- > 0 && !b)`, `for (; !b; type--)`), and assignment forms (`|=` with a
  bool, an int, a `!= 0`, a ternary, `b | x`) against three test forms: none keeps the `or`; some reach 796 bytes with
  another layout (ratio 0.48). The flag's DWARF location list is const 0, then const 1 from the bit test on, with no
  register range: the `b = true` store survived as a dbg.value in the original, ours has only const 0 (GVN folded the
  flag to false in the loop). GVN's `propagateEquality` replaces a phi's incoming value on the backedge (the edge
  dominates that use), so any shape whose entry value is known false folds it.
- `TestPedStuck`'s selects: the original branches on the LOS result (`cmp r0, #1`, if-converted to `ite eq`);
  `== true`/`!= false`/none and a 5001 default give the same select; a ternary is 48 bytes longer.
- `ScanForCollisionEvents`: `-debug-only=simplifycfg` shows the sink (`SINK: instruction can be sunk` for the
  fadd, the z fmul and the speed.z load, one phi each) in the first SimplifyCFG after inlining. The DWARF puts the
  third DotProduct at line 3353, eight lines after the second (3345): something without code sat between them.

**Next**

- `FindClosestAcquaintance` (then `IsScanPermitted`), `TestPedStuck`'s selects, the fHitSpeed chain; then the data
  order and the move to `src/`.
