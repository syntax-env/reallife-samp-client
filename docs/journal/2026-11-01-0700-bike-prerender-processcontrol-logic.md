# 2026-11-01: Bike pass 6: PreRender matches; ProcessControl 4 logic slips fixed, 8 bytes from the original (#185)

## Done

- `CBike::PreRender` matches (Bike.cpp 66 of 69). Logic slips fixed: the siren's left/right vectors were swapped
  (the original's `SirenCoorsL` is (+0.28, ...), used with corona id `this + 22`; `SirenCoorsR` is (-0.28, ...) with
  id `this + 21`; the DWARF's stack offsets showed it), the front fork node is `m_aBikeNodes[6]`, not 8, and the
  exhaust speed divisor is `0.00555556f` (as in `Automobile.cpp`), not `0.0055556f`. Shapes: `TimeVal =
  CTimer::GetTimeInMilliseconds() & 511;` on its own line (4125's `&` at column 45; the DWARF's `TimeVal` is the
  masked value) and `Blue = 255 - Red;` in each branch (the else branch's free line 4137), which gives the
  original's two phis; the exhaust condition is `bEngineOn && !(MF_NO_EXHAUST) && speed < 130 && !bIsDrowning`
  (keeps the two flag bits as separate tests); the wheel-line choice is `if (a >= 1.0f && b < 1.0f) 1 else 0`; the
  skid-smoke flag is a FAKEMATCH inverted ternary (#1046).
- `CBike::ProcessControl` 12292 to 12236 bytes (the original 12244), idiff ratio 0.81 to 0.994; the frame and spill
  slots are now the original's. Logic slips fixed: the ped-collision test is `pDriver && (pDriver->IsPlayer() ||
  (pPassengers[0] && pPassengers[0]->IsPlayer()))` (line 1756's columns; the null-driver branch goes straight to
  the reset); neutral handling is `GetStatus() != STATUS_PLAYER && GetStatus() != STATUS_PLAYER_REMOTE &&
  (hFlags & 8)` (the player gets the biases); the two steering turn forces pass `aWheelOffsets[2]` as the force and
  the steer vector as the offset (the original's argument registers); `fSideForce /= MAX(...) * 0.008f` applies
  after the whole if/else chain (the attached and no-contact paths reach it too); the second front-wheel copy (lines
  2806-2816) has no `bStabiliseToVertical` reset; the surface-shake frequency is `40 + pad * 200 * ... `, capped at
  150 (the constants were swapped). Shapes from the columns: lines 1810-1829 (`TurnResistance.x *= 1.0f/(...)`,
  separate `Pow` lines, `TurnResistance = -1.0f * GetMatrix().GetUp() * fTempTurnForceY * m_fTurnMass`, `CVector
  TurnOffset = ...`; this fixed the 8-byte frame), the bias constants (`(2.0f * ...)`, `REAR_TRAC_BIAS = ... :
  (2.0f - FRONT_TRAC_BIAS)`), `m_vecAveGroundNormal = m_vecAveGroundNormal / (float)nNoOfContactWheels`,
  `SetSurfaceTypeA(60)` before `SetSurfaceTypeB(1)`, `m_fDesiredLeanAngle = f * m_fDesiredLeanAngle` (all three
  arms assign, so the store sinks), and `m_fGasPedal`/`m_fBrakePedal` where the DWARF inlines no getter.

## Learned

- A float component in a core register with `movw`/`movt` float constants: the local is assigned whole later
  (`docs/symptoms/float-in-a-core-register-from-a-whole-vector-copy.md`); that was ProcessControl's 8-byte frame.
- A 4/0 select hoisted before a loop survives InstCombine only when the nested selects can't fold into one `and`
  (`docs/symptoms/hoisted-select-needs-an-unfoldable-nested-select.md`).
- Separate stores that ours tail-merged into one (`m_nTestPedCollision`) were a condition-structure slip, not a
  register question: the original's else store reuses the entry block's zero register because it is an immediate
  successor of the entry block (MachineCSE only reuses cheap constants from immediate predecessors).
- idiff with stack offsets masked (a filter on `[sp, #...]`) and our source lines next to each difference made the
  remaining gaps quick to find; most were logic slips visible from constants, argument registers and branch targets.

## Next

- ProcessControl: line 3016's selects nest the other way (gas outer, state inner), the bump-shake test on line 3144,
  the `m_vecOldSpeedForPlayback` store order and a few commuted `vmul`s (the draft's first comment lists them).
- SetupSuspensionLines, ProcessEntityCollision: same size; candidates for `config/nonmatching.csv` once
  ProcessControl matches.
