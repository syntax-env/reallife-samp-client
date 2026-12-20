# 2026-11-01: Bike pass 7: ProcessControl down to three commuted vmuls (#185)

## Done

- `CBike::ProcessControl` (`wip/Code/Vehicles/Bike.cpp`): idiff ratio 0.994 to 0.999, 12236 to 12240 bytes (the
  original 12244); every instruction now matches but three `vmul`s at line 3355, and the remaining 4 bytes are
  constant-pool placement (IR surgery swapping those three operands gives all 3451 instructions aligned, still
  12240 bytes: `-0.08f`/`-0.14f` land in an earlier pool in ours). Fixed from the DWARF and the line table:
  - line 3013, the wheel-state copy, is one statement on one column: `for (i = 0; i < 2; i++) m_aWheelState[i] =
    WheelState[i];`. That fixed line 3016's select nesting (gas outer) and the surviving first store
    (`docs/symptoms/element-copy-loop-keeps-select-nesting-and-first-store.md`).
  - the side-force chain's arms in the original's order, `else if (m_nPhysicalFlags.bInfiniteMass) {...} else
    DotProduct(m_vecMoveSpeed - vecOrigMoveSpeed, ...)` (line 2892:12 is the bit test, the other arm's
    `operator-` is on line 2900): the `m_vecOldSpeedForPlayback` stores interleave as in the original
    (`docs/symptoms/else-if-arm-order-sinks-or-tail-merges-a-shared-tail.md`).
  - `DotProduct(GetMatrix().GetRight(), m_vecAveGroundNormal)` (the inlined body's `v1.x` column loads the
    matrix), and line 3329 read from its columns as `ApplyMoveForce(WHEELIE_STEER_MOVE_FORCE_MULT * fSpeedMag *
    CTimer::GetTimeStep() * RideAnimData.m_fBarSteerAngle * pBikeHandling->fWheelieSteerMult * m_fMass *
    GetMatrix().GetRight() * fSpeedMag)` (no spaces in the original: each `*` and operand load lands on its
    column), which fixed the vmuls at lines 1788-1810 of the old draft.
  - the bump-shake loop: `if (GetStatus() == STATUS_PLAYER || GetStatus() == STATUS_PHYSICS) { if (fWheelRatioDiff
    > fBumpShakePad) fBumpShakePad = fWheelRatioDiff; }` (line 3125's `||` column; one inlined `GetStatus`), which
    keeps the original's branch (`docs/symptoms/or-of-two-states-around-a-max-keeps-a-branch.md`);
    `fWheelRatioDiff` declared on 3121 and assigned on 3122.
  - no code change, DWARF only: `fSideForce *= (STOPPIE_RUDDER_EFFECT_MULT * m_fTurnMass * CTimer::GetTimeStep());`
    on its own line (3352's columns), and the three tuning statics are `static float`, not `static const float`
    (the DWARF's type is `float`).
- Bike.cpp stays 66/69; the chunk doesn't close (ProcessControl would be a third straggler next to
  SetupSuspensionLines and ProcessEntityCollision).

## Learned

- A line-table column for every `*` and operand load of a one-line expression reconstructs the source text,
  spacing included: line 3329 had no spaces round its `*`s, which is how the 9- and 21-character gaps matched
  `fSpeedMag` and `CTimer::GetTimeStep()`.
- The if-converter takes a one-instruction triangle at any branch weight on this target (`isProfitableToIfCvt`:
  1 cycle against the branch plus a misprediction penalty of 10); IR surgery with `!prof` weights only moved the
  register allocation. A triangle the original leaves as a branch means another CFG, not another probability.
- An InstCombine-built multiply (from folding a negation) takes the other operand order; the original's three
  vmuls at line 3355 fit that, but its location list has `fSideForce`'s positive dot product in D0, so the negated
  spellings (`-DotProduct(...)` with a positive constant) are contradicted and weren't kept.

## Next

- ProcessControl: line 3355's `fSideForce * GetMatrix().GetRight()` (matrix component first in the original;
  Reassociate's ranks put the reloaded component after the two calls, so something makes `fSideForce` a cast or
  negation for InstCombine, or the source differs), then check the constant pool (expected to follow).
- SetupSuspensionLines, ProcessEntityCollision: unchanged (the draft's first comment).
