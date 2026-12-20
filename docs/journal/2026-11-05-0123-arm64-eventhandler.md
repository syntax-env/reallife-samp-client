# 2026-11-05: arm64, EventHandler links (#1841)

**Done:** `CEventHandler::ComputeDraggedOutCarResponse` matches on arm64 (167/167, armv7 153/153 still) and
`EventHandler.o` links from source; its row is gone from `config/nonmatching-arm64.csv`.

**Learned:** the wave 8 reading was wrong: nothing sinks these stores in the IR, and SimplifyCFG's one conditional
predecessor doesn't come into it. Old and new source keep the same number of stores through every IR pass;
`-print-after-all` shows them part at the Control Flow Optimizer, the branch folder's tail merge (the function's
`STRXui`s go from 20 to 19 in the old source, to 16 in the new). The line table had the answer: `case TASK_NONE:`'s store is on line 1241, just after the `switch` on 1238, and
ours had that case last. There its `str xzr` block fell through to the test after the switch, and nothing can merge
into a store of `xzr`. With the case first, `TASK_COMPLEX_DESTROY_CAR`'s block falls through and its `str x22` takes in
the other three. See `docs/symptoms/arm64-merged-case-stores-show-which-case-is-last.md`.

The same columns also show `iTaskType` and `pLeaveCar` belong to the function's scope (DWARF) and the `switch` at one
tab (1238:2, 1237:23). So the opening `if` no longer encloses the rest: `if (!m_pPed->IsPlayer() && pVehicle) { ...
return; } else { return; }`, then the rest at function level. `dwcmp --scopes` is now clean on both architectures.

**Unconfirmed:** which early return it was. `if (m_pPed->IsPlayer() || !pVehicle) return;` gives the same bytes on
arm64 and the same scopes. The `!` before `m_pPed` (1210:8 with `IsPlayer` at :16) is why the `else` form stayed.

**Next:** nothing left for #1841's match. `dwcmp` still lists `IsKillTaskAppropriate`'s locals (`pWeapon` should be
`const CWeapon *`, `pWeaponOther`'s missing), which don't change code here.
