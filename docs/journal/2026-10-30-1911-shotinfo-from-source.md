# 2026-10-30: ShotInfo from source (chunk #197)

## Done

- `Code/Weapons/ShotInfo.cpp` moved from `wip/` to `src/` (5/5 functions); `make` is identical. `CShotInfo::Update`'s
  nearby-peds loop is a `while` loop: `nNumNearbyPeds = 16; while (nNumNearbyPeds > 0) { pThisPed = ...[n];
  nNumNearbyPeds--; if (!pThisPed || !pThisPed->IsPointerValid() || pThisPed->m_nPedFlags.bInVehicle) continue;
  ... }`. The radius clamp is `fRadSqr = m_fShotRadius; if (fRadSqr < 1.0f) fRadSqr = 1.0f;` (lines 229-231; no
  inlined `CMaths::Max` in the DWARF), same code as `Max`.
- `.bss` order: `gaShotInfo` is defined before `CShotInfo::ms_afRandTable` (the piece's symbol offsets); the other
  order relinked with every data address 0x50 off (funcdiff passes, only `make` caught it).
- `wip/Code/Weapons/ProjectileInfo.cpp`: Update now declares `CVector vel;` and assigns `vel = CrossProduct(...)` on
  the next line, as the DWARF says (declaration line 878, call on 879). That gives the original's frame (0x110) but
  64 bytes more code (3664 against 3600). The first comment lists what else was tried for AddProjectile.

## Learned

- How the `while` loop was found: `for`, the `if` spellings and the loop bounds all gave the same code. An IR
  experiment then showed the cause. Compile the `-S -emit-llvm` output with `-Xclang -disable-llvm-passes` and
  move the flag test's block out of its place after the call's block (the function's values renamed so the
  blocks can be moved). That alone matched, wherever the block went. The `while` form with `continue` gives that
  block order. Symptom: `docs/symptoms/while-loop-continue-keeps-tests-apart.md`.
- The line table's columns pointed to that shape. The latch's `>` column fits `while(nNumNearbyPeds > 0)` written
  without a space after `while`; the author also writes `if(` (line 219). Line 241's columns fit
  `!pThisPed || !pThisPed->IsPointerValid() || pThisPed->...bInVehicle`.
- Whether the decrement is a separate statement or `ppNearbyPeds[nNumNearbyPeds--]` is **unconfirmed**: both match,
  and the line table can't tell them apart. Both read entries 16..1 of the 16-entry scanner array (index 16 is
  `m_pClosestEntity`), as the original does.
- Round-tripping `ProjectileInfo.cpp` through `-S -emit-llvm` changes AddProjectile (2372 bytes, not 2392), so IR
  experiments on that function don't show what the source compiles to.

## Next

- ProjectileInfo (chunk #197 stays open): AddProjectile needs the FREEFALL_BOMB and FLARE cases to compile alike so
  their tails merge (constant in r1, TimeExpires add at the GetIsPhysical join). Update needs the ROCKET case's
  line-of-sight sequence to merge into ROCKET_HS's (lines 926-934 against 1128-1136), plus the original's hoisted
  constants. Try the lines' columns on both cases first.
