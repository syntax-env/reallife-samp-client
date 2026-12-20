# 2026-10-31: ProjectileInfo's Update matches from the DWARF's const values; Bmx's lean-force arms

Closing attempts on #197 (ProjectileInfo.cpp) and #186 (Bmx.cpp).

## Done

- `CProjectileInfo::Update` matches (3600 bytes; ProjectileInfo.cpp 12 of 13). `tools/dwcmp.py` listed what the
  draft lacked; every fix is from the DWARF or the line table:
  - `CVector vecTestPos = pProj->GetPosition() + pProj->m_vecMoveSpeed;` (line 819: an inlined `GetPosition` and
    column 56 on an unused local), `float fx = 0.0f;` etc. on lines 843-845 (const 0 location lists);
  - the rocket's thrust is `CTimer::GetTimeStep() * 0.008f * GetForward()` (`operator*(float, CVector)` inlined);
  - `OurPosInFuture` and `PredictTarget` are initialised, then overwritten `if (bSuperMissiles)` (one `Min` per line);
  - `Accel = 0.009f`, `*= 1.3f` for the player (the original's constant is one ulp below `0.0117f`; the location list
    has 0.009 then 0.0117), the `> 0.8f` test before `if (bSuperMissiles)`, which declares the unused `A` and `D`;
    `Friction = 1.0f` at its declaration;
  - a logic slip: the particle loop's random 0.08-0.12 goes to `m_life` (+0x18), not `m_size` (the last stack-slot
    difference).
- `AddProjectile`: MOLOTOV's minimum speed is an `if` (no `CMaths::Max` in the DWARF); `fTransY`/`fTransZ` are const
  0 for the whole function, so the z speed is written inside the `CVector`. It went from 2388 to 2348 bytes against
  2384: what's left is the owner/ProjType register pair (r10/r5) the other way round.

## Learned

- An unused local's initialiser still changes code: its dead address arithmetic is CSE'd with later uses
  (`docs/symptoms/unused-local-initialiser-pins-registers.md`). Here it took Update's alignment from 0.54 to 0.79.
- A constant one ulp off can be a folded product, and a local's location list shows each constant it held
  (added to `docs/symptoms/float-constant-from-a-folded-difference.md`).
- `CBmx::ProcessAI` (12 bytes over, not fixed): in the original the two lean-back arms (model 468 or not) are never
  merged at the IR level. Both arms run to the end in the original's machine code and are tail-merged from the `vadd`
  (line 0), and the lean-forward arm joins them at the `vsqrt` (all three `ApplyTurnForce` tails merged). With one
  `ApplyTurnForce` after the if/else (the draft), SimplifyCFG sinks the arms into selects; with an `ApplyTurnForce`
  in each arm the arms stay apart (its join has two conditional predecessors, which stops sinking in LLVM 5), but
  ours schedules the magnitude loads before the gas-pedal math, so the arms don't tail-merge (2904 bytes). IR surgery
  (a diamond instead of the selects) is undone by the ARM backend's own SimplifyCFG. Nothing tried keeps the
  original's schedule; the shared header bodies of PR #925 don't change it.

## Next

- AddProjectile: where `fTransY`/`fTransZ`'s zeros are assigned (their DWARF order is after Elasticity, before
  fSpeed), then the r5/r10 swap.
- Bmx ProcessAI: find what puts the gas-pedal math first in each arm (the vsqrt at the shared join suggests the
  arms' blocks end before the square root).
