# 2026-11-01: PlayerPed's ProcessWeaponSwitch matches; SetRealMoveAnim's logic slip; HandleTapToTarget's pool loops

**Done:** chunk #160 (pass with the DWARF's inlined calls, the line table's columns and the debug compiler's traces).

- `wip/Code/Peds/PlayerPed.cpp`: 100 to 101 of 106.
  - `ProcessWeaponSwitch` matches. Three source shapes: the out-of-ammo weapon search runs after the whole if/else-if
    chain that sets `m_nChosenWeapon` (the original's arms only load the constant, one store is shared:
    `docs/symptoms/constant-stores-merged-before-a-shared-loop.md`), which also moved that part last and made the
    jump tables `tbh`; `m_bDontAllowWeaponChange` tested before `m_bInVehicleDontAllowWeaponChange` (the original's
    bit 3 and bit 11 tests stay apart); the jetpack arm as `if (type != UNARMED && ammo > 0) chosen = 2; else return;`
    (`cmp #0; ble`). The columns of line 1953 suggest `m_WeaponSlots[WEAPONSLOT_TYPE_HANDGUN]` and an `else if` one
    tab deeper (unconfirmed; same code).
  - `SetRealMoveAnim` (2704 to 2524 of 2640): a **logic fix**, the turn-on-the-spot condition is
    `ForceCameraBehindPlayer && AimWeaponLeftRight && Mode == FOLLOWPED` (all three skip to the same block; the draft
    had `== true || (...)`: `docs/symptoms/and-chain-written-as-or.md`); `ratio == 0 && pSprint == NULL` in that
    order (columns 27 and 52); `fabsf` where the draft had `ABS` (one `AimWeaponLeftRight` call, a `bic`);
    `CTimer::ms_fTimeScale` written directly (no inlined `SetTimeScale`); `SetFlag` before `SetBlendAmount`/
    `SetBlendDelta` and `ClearFlag` before `SetBlendDelta` as the DWARF's inlined-call lines give them; the start-walk
    test as `if (pStartWalk && (!running || time >= total)) { delete ... }` then `if (pStartWalk && SPRINT)`; the sprint
    branch as `if (!pSprint) {...} else if (delta < 0) {...} if (pSprint) UpdateStatsWhenSprinting();`, `pWalk`'s
    blend amount tested first, `1.0f + delta`; `delta < 0 && amount < 0.8` (columns 44/73). dwcmp now lists only the
    1622/1623 stores; the rest is register allocation and block placement (first comment).
  - `HandleTapToTarget` (2300 to 2296 of 2288): the object and vehicle loops loop on `nPoolSize` set from their pool
    (the DWARF inlines `GetSize` on its own line, the original's bound is loaded once:
    `docs/symptoms/pool-size-cached-in-an-existing-local.md`). The ped loop's difference is the greedy allocator's:
    it evicts 0.66 for the {1.0, undef} D register both `vmin` use (weights 5.5e-5 and 7.3e-5,
    `-debug-only=regalloc`), where the original rematerialises 1.0. MachineLICM hoists both (they're
    rematerialisable), so it isn't LICM's decision.
  - `ProcessControl`: the move-state switch and the other leads in the first comment, untouched (same size).

**Learned:**

- Columns tell `&&` from `||` and `== true`: a call followed directly by an operator column means no comparison
  between them. Check a condition's branch targets before trusting the draft's operator.
- dwcmp's "calls extra" for an accessor (GetPlayerData) in each arm of a chain can mean the arms' stores were merged
  into one in the original, i.e. code after the chain that the draft put in an arm.

**Next:** `SetRealMoveAnim`: pStartWalk/pSprint register choice and the tail's placement (the 1325-1334 lines are one
tab deeper than their if: an enclosing block to find); `HandleTapToTarget`: the D register's weight (the columns
put two more characters between `-` and `/` in the score lines); `ProcessControl` as before. The unit can't move to
`src/` until those two have the original's size.
