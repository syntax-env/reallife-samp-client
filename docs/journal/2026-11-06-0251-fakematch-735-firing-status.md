# 2026-11-06: #735, GetPlaneWeaponFiringStatus's fail path falls out of the scope

**Done:** `CVehicle::GetPlaneWeaponFiringStatus` no longer needs the early return of the failure. The columns' positive
`if(pTarget && pTarget == plane->m_pLastMissileTarget && delta_ms > 1500) { ...; return pTarget; }` matches on both
architectures once the failure only sets `iFireOrdnance = ORDNANCE_TYPE_PRIMARY` (in the inner and the outer `if`'s
`else`) and the one `return NULL;` follows the outer `if`. No FAKEMATCH is left in `Vehicle.cpp`.

**Learned:** the earlier passes tried every shape where the fail path `return`s. With the `return` only after the scope,
the success path's `return` still crosses the scope's lifetime cleanup and the fail path falls into the same cleanup
block, with another destination. The first JumpThreading (`-print-after-all`) threads the fail path through it, into
`cleanup.thread` right after the compare, and that block holds the fail store; the success block then merges into the
cleanup block's place after it. So the fail block comes first without any negated condition, and the compare stays
`bls #1500`. The row in `docs/decompiling.md` §4 says so.

**Also:** the line table's rows were one over ours at the function's end: the original's
`gCrossHair[0].clearTargetTimer = 0;` has no row of its own, because it's in both arms of `if (delta_ms > 1500)` and got
sunk. With it there, the row offsets and line-0 rows equal the original's on both architectures.

**Unconfirmed:** `else { ...; }` against a plain statement after the inner `if` gives the same code on both
architectures, so the inner `else` is a guess; lines 9617-9635 of the original have room for either.
