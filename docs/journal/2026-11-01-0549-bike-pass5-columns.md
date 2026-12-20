# 2026-11-01: Bike pass 5: ProcessRiderAnims and DamageKnockOffRider match from the columns (#185)

## Done

- `CBike::ProcessRiderAnims` matches. From the line table's columns: `if(!pAnimDriveBy && CMaths::Abs(fForwardSpeed)
  < 0.02f)` (the dot product's last add then stays above GetBikeRidingSkill), the passenger/non-player arm comes
  first (`if (!bIsPlayer || pPassengers[0]) {...} else if (fReqLeanFwd > -1.0f)`), the wheelie lean clamps test
  `m_fBrakePedal > 0.5f && fForwardSpeed > 0.01f` and `m_fGasPedal > 0.5f && fReqLeanFwd <= 0.0f && fForwardSpeed <
  0.3f * ...`, the blend normalisation is an if/else of `CMaths::Abs(x / fTempTotal)` / `CMaths::Abs(x)` (lines
  5806/5807/5812), the lean-rate blends are `req * (1.0f - rate) + anim * rate`, and `fLeanFwdRate_Timed` is assigned
  inside `if (bIsPlayer)` (its Pow's call line is two below the declaration). Logic slip fixed: the passenger arm
  resets `fReqLeanFwd = 0.0f`.
- `CBike::DamageKnockOffRider` matches: `fFrontDotProd` holds `CMaths::Abs(DotProduct(...))` (line 715 inlines the
  Abs, 716's constant fits `if(fFrontDotProd > 0.85f)`), line 744 recomputes the dot (`pDriver && DotProduct(...) >
  0.0f`), and line 756 is `fFallImpulse > 75.0f || (CantBeKnockedOffBike == 3 && fFallImpulse > 20.0f)`.
- PreRender: the suspension-history clamps are `if (r[1] < r[0]) ratio = (r[1] - ratio) / ...; else ...` (line
  4009: the compare at the condition's start, the second load at column 26, merged arms): that stretch matches and
  the DWARF's missing CMaths::Min is accounted for. Size unchanged (3080 against 3100).
- ProcessControl (DWARF/columns, no size gain): chained `a[0] = a[1] = X` at 2233/2234; the side-stand bar steer is
  `bOnSideStand && m_fBarSteerAngle < max` plus a second `if (bOnSideStand)` (line 1945), and `fRightUp =
  MAX(-1.0f, MIN(1.0f, ...))` (1950, the macro's column); that stretch matches, the function is 12292 bytes now.
- Bike.cpp: 63 to 65 of 69.

## Learned

- Many of today's `&&`s compile in the opposite order from the source (Reassociate ranks); reading the source order
  from the columns and writing that fixed four conditions here. When the column order is right and the compiled order
  still differs, the operand itself may be different (a recomputed expression:
  `docs/symptoms/recomputed-dot-keeps-a-pointer-test-first.md`).
- A constant's register used as a variable on one path showed a missing reset
  (`docs/symptoms/constant-register-standing-in-for-a-variable.md`); an inlined call's line below the declaration
  showed a declare-then-assign inside an `if` (`docs/symptoms/inlined-call-line-below-the-declaration.md`).

## Next

- PreRender: the hoisted 4/0 skid-smoke flag (`select` before the loop), `this` spilled to sp+0x68, the siren
  vectors' stack slots.
- ProcessControl: block placement of the wheelie-damping block and the 8-byte frame; keep reading conditions'
  columns (the side-stand one was found that way).
- SetupSuspensionLines, ProcessEntityCollision: same size; candidates for `config/nonmatching.csv` once the others
  have their sizes.
