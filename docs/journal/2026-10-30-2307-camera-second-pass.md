# Camera.cpp second pass (chunk #122)

## Done

- `wip/Code/Core/Camera.cpp` from 209 to 211 of 218 function symbols matching: `CCam::Init` and `CCam::LookLeft`.
- `CCam::Init`: statement order of the member initialisations from the line table (a store merged into another
  statement's `strd`/`vst1` leaves a gap in the lines): `BetaSpeed` after `m_fRealGroundDist`, `DistanceSpeed` after
  `Distance`, `m_bFixingBeta` after `m_fTiltSpeed`.
- `LookLeft`'s layout: `CCam::Process` calls `LookRight(false)` directly (line 1000, no inlined `LookLeft` record), so
  `LookLeft` is no longer referenced early and lands where the original has it.
- `CCam::Process` from 0.849 to 0.936 (helper): the player-smoothing condition tests the distance first (inlined
  `MagnitudeSqr` on line 629, the other calls on 630); clang tests the time step first anyway (merged and re-split
  float compares). `bLookLeft`/`bLookRight` as ternaries on `bIgnoreLeftRight` (columns).
- `Process_FollowCar_SA` (helper, no code change, still 0.90): zero initialisers for `fTargetDiff`/`fDiffMult`/
  `fDiffCap` (DWARF const ranges), the lexical block before the swing assignments, `fAltSpeed` split over lines 4327/
  4328 (**unconfirmed**: which local line 4327 stores to), `fDiffMult * (...)` operand order from the columns.
- Notes updated: `Process_AimWeapon` is at 0.987 now (its old note said ~0.82).

## Learned

- Symptom files: `loop-header-phi-order-swaps-two-movs.md` (BirdyCam: swapping the loop header's two phis in the IR
  matches; no source shape yet), `merged-member-stores-order-from-the-line-table.md`,
  `or-of-fp-compares-reordered-by-merge-and-split.md`, `wrapper-laid-out-late-caller-calls-the-target.md`.
- `Process_Rocket`: the original treats `m_LastHSMissileLOSTime` (`uint32 : 31` in every unit's DWARF) as 0/1: it
  tests `(t31 ? now : now - 1) > 1000` and stores `now > 1`. `CVehicle::ScanAndMarkTargetForHeatSeekingMissile` does
  the same with CPlane's field, so it's a source idiom; `bool : 31` comes closest. Unsolved.
- `Process_FollowCar_SA`: the original's DWARF swaps the location ranges of `fTargetBeta` and `fHeadingBeta` against
  ours (lines 4303-4334); an IR experiment there is the next lead.
- `Process_AimWeapon`: line 2255's columns give `X && pPed->m_pMyVehicle && pPed->m_pMyVehicle->pDriver ...`, no code
  change; the fight-aim angle registers are swapped although the locals' lines and statement order agree.

## Next

- CamControl, Process_FollowPed_SA, Process_FollowCar_SA, Process_AimWeapon, CCam::Process, Process_Rocket,
  Process_DW_BirdyCam (first comment).
