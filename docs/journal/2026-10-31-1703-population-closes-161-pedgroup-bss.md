# 2026-10-31: Population.cpp builds from src/ (#161); PedGroup's .bss order (#157)

**Done (chunk #161, `src/Code/Peds/Population.cpp`):**

- `CPopulation::ManagePed` matches (692 → 708 bytes). Line 660's columns put `pPed->DontUseSmallerRemovalRange` at 54
  and the `&&` at 81, which the on-screen test's branch takes: the time test is written first,
  `if (CTimer::GetTimeInMilliseconds() > pPed->DontUseSmallerRemovalRange && !bPedIsOnScreen)`. Written the other way
  round (the draft), jump threading merged it with line 667's on-screen test
  (`docs/symptoms/and-operand-order-decides-threading-of-a-later-bool-test.md`). Also from the columns (no code
  change): line 560 has a `!` at column 6, so the body sits in `if (!pPed->IsPlayer())`; line 663 starts at the
  condition column of line 661, so the three Looking* tests continue the camera-mode condition.
- `TestSafeForRealObject` matched already on main (the draft's comment was stale).
- `CPopulation::AddExistingPedInCar` had no return, so clang gave it no code and `DealWithZoneChange` moved up;
  `return pPed;` (its `bx lr` is a statement at line 3102, column 2) makes `make` identical
  (`docs/symptoms/non-void-function-without-a-return-has-no-code.md`).
- `AddToPopulation`'s `bIsSecurityGuard` and `bMorePedsNeeded` start `false`, as their DWARF `const_value 0` says
  (no code change).
- `AddToPopulation` goes in `config/nonmatching.csv` (same size, idiff 0.999): two `mov #-1` in the other order.

**Learned:**

- The `mov #-1` pair: the couple occupations live in memory (`ChooseCivilianCoupleOccupations` takes them by
  reference), so their values at the joins are phis GVN creates when it forwards the later loads; SSAUpdater puts each
  new phi first in its block, so a block's phi order is the reverse of the order GVN met the loads. The original has
  the female phi first in the join after line 1389 and the male one first in the cop path's join before line 1461;
  ours has female first in both. `if (NewPedFemaleOccupation >= 0 && NewPedMaleOccupation >= 0)` at line 1479 flips
  both. A source order that gives the mixed result wasn't found.
- PedGroup (#157, no pull request: nothing improved):
  - Moving the unit to `src/` with ComputeResponseLeaderEnteredCar and ComputeResponseLeaderExitedCar in
    `config/nonmatching.csv` leaves `.text` identical; `.bss` differs (the original puts `CPedGroups::ms_groups`
    before the six allocators, ours after) and so do the unwind tables (`.ARM.extab`, `.ARM.exidx`; not looked
    into). The DWARF's variable order and the static initialiser (allocators first,
    which only matches with the allocators defined first) say the allocators are defined first. Clang appends a
    global to the module at its first reference or definition, so the original referenced `ms_groups` before the
    allocators' definitions, and nothing in `.text` does. The original's initialiser inlines `__cxx_global_var_init`
    to `.5` (the allocators) and `.7` (`ms_groups`); ours has `.6` for `ms_groups`, so the original created one more
    dynamic initialiser between them that left no code or DWARF variable. Unsolved; the lead is whatever made `.6`.
  - ComputeResponseLeaderExitedCar: the draft's `if` form differs from the original by a single `uxtb` after the
    `AnimGroup - 15` range test (idiff 0.996); the switch form tried (`case 15: case 16:` then `default:`, with
    `if (!pVeh) continue;` or nested) is 0.904. Line 1902's columns (member at 18, `&&` at 31 and 68, the
    condition at 7) spell the positive test `if(pFollower->m_pMyVehicle && pFollower->m_nPedFlags.bInVehicle &&
    pFollower->m_pMyVehicle == membership.GetLeader()->m_pMyVehicle)` with `pVeh` set in its body; that gives the
    same code as the draft's negated form.
  - ComputeResponseLeaderEnteredCar's second latch: the IR has `icmp slt %iv, 6` there, and LoopSimplify's outer-loop
    header (the null-follower path leaves `iSeat` and `pLastFollower` unchanged, so the header phis are partitioned)
    comes right after that latch in IR order, so ISel inverts the branch (`cmp #5; ble`). The original's block order
    differs. `CPedGroupMembership::IsFollower` has a local `b` in the DWARF; adding it (`b = true; break;`, or unused)
    doesn't change EnteredCar.

**Next:** AddToPopulation's phi order; PedGroup's `__cxx_global_var_init.6` (then the unit can move with its two
same-size functions in `config/nonmatching.csv`).
