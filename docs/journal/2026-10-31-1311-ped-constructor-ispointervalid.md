# 2026-10-31: Ped.cpp 132/149 (constructor and IsPointerValid match)

**Done (chunk #154, `wip/Code/Peds/Ped.cpp`, 129 → 132 of 149):**

- **The constructor (both copies)**: the inlined `CAEWeaponAudioEntity` constructor stores
  `m_bMiniGunSpinActive` alone and merges the next two bytes in CPed, but merges the first two in
  `CAudioEngine::InitialisePostLoading`. The line table of both copies has three statements on lines 49, 50 and 51
  of the header (the frequency index, the spin flag, the fire flag): written as three statements in that order
  (`src/Code/Audio/AEWeaponAudioEntity.h`, not the chained `Spin = Fire = false`) both copies match, AudioEngine.cpp
  still 87/87 and `make` identical.
- **IsPointerValid**: columns give `if(Index < 0 || Index >= 140)` (the `||` at column 15) with an early
  `return false`, and the last `if(` at one tab has its last leaf at column 5; `Index` is declared, then assigned
  (DWARF: declaration 8516, inlined GetIndex 8518). `if (GetHeadPtr() == NULL && this != FindPlayerPed(-1)) return
  false; return true;` lays the `return false` block out as the original does (the `!= NULL ||`/`return true` form
  if-converts both returns).
- **GiveWeapon**: the ammo clamp is `m_nAmmoTotal = MIN(m_nAmmoTotal, 99999)` on its own line (6513: the store at
  column 37, the macro at 39). Still register allocation only.
- **OurPedCanSeeThisEntity**: the early test is an enclosing `if(bForTargetingPurposes || (fDotProduct >= 0.0f) &&
  vec2DTargetEntity.Magnitude() < 40.0f)` (columns 27, 52, 85, last leaf 5) with `return false` at the end; still
  not matching (see the function's comment).

**Learned:** the original's `OurPedCanSeeThisEntity` merges its two line-of-sight calls after register allocation
(tail merge), keeping the 0 result in r4; every arm shape tried (`return !LOS`, `if (LOS) return false; else return
true;`, `if (!LOS) return true;`, `== false`) merges them in IR instead. `SpecialEntityCalcCollisionSteps`'s
`nNumChecks` is `= const 1` in the DWARF (only the early return's value): returning from the branches or casting the
unarmed value didn't keep the original's per-branch conversion.

**Next:** the register-allocation near misses (GiveWeapon), Render, PositionAnyPedOutOfCollision,
CalculateNewVelocity.
