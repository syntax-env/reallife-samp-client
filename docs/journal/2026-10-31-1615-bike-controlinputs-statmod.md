# Bike: ProcessControlInputs matches, ProcessAI's stat modifier (chunk #185)

## Done

- `CBike::ProcessControlInputs` matches (Bike 61 to 62 of 69): the comedy-controls gas test is
  `CTimer::GetTimeInMilliseconds() % 16384 < 12288` (keeps the original's `ubfx`/`cmp #2`/`ls`), and the
  `DisablePlayerControls` block sets the brake, handbrake and gas in the DWARF's order (lines 4731-4733).
- Logic slip in `CBike::ProcessAI`: the lean-back force (`m_fLeanFwd < 0`) scales by
  `GetFatAndMuscleModifier(STAT_MODIFIER_BIKE_WHEELIE_MULT)` (11), not `BALANCE_DAMPING` (13); the lean-forward one
  keeps 13. ProcessAI's only difference left is the wrecked case's flag load.
- DWARF-only fixes (same code): every `ABS` is `CMaths::Abs` (the DWARF inlines it at each of those lines), and the
  model info lookups in SetupSuspensionLines, ProcessControl, ProcessAI and PreRender use `m_nModelIndex` (no inlined
  `GetModelIndex` there).

## Learned

- `(t % 16384) / 4096 < 3` and `((t >> 12) & 3) <= 2` fold to an and/compare-equal; comparing the remainder itself
  doesn't (`docs/symptoms/two-bit-time-test-folds-to-and-compare.md`).
- DamageKnockOffRider: the original sinks the whole `1.0f - skill * k` (k 0.5/0.6) into one block at line 706 before
  InstCombine; ours only sinks the call, after InstCombine has made each arm `skill * -k + 1.0f`. Not solved.

## Next

- See the draft's first comment: ProcessControl, ProcessRiderAnims, DamageKnockOffRider, SetupSuspensionLines,
  ProcessEntityCollision (induction registers), PreRender, ProcessAI.
