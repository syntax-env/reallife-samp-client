# PC forms, wave 23: #2536, #2537 (on top of #2526)

## Done

Checked the two issues the maintainer opened from the PC 1.0 match against Android's binary, on top of #2526 (which
had already changed both functions for #2520 and #2521). armv7 and arm64 byte-identical throughout.

- #2536 `CTaskComplexKillCriminal::CreateFirstSubTask`: the partner's task is `pDriverTask`, tested as
  `!pDriverTask || pDriverTask->GetCriminal() != m_pCriminal`, and both partner events are `eventHate`. Adopted:
  dwcmp no longer misses `pDriverTask`, `eventHate` (twice) or the inlined `GetCriminal`, nor lists `pPartnersTask`.
  The test line's columns fit only this text: the original's rows are 1609:10 (`!`), :23 (`||`, 13 later:
  `!pDriverTask `) and :56 (`m_pCriminal`, 33 later: `|| pDriverTask->GetCriminal() != `), and ours have the same
  spacing (976:21, :34, :67).
- #2537 `cTransmission::CalculateDriveAcceleration`: the free-revs and both speed-limit clamps are `MIN`, as
  `MIN(1.0f, x)`. Every instruction of a macro's arguments gets the macro's column, as the original's rows have
  (278:20 for the whole free-revs expression with the store at 278:18; 326:28 / 330:28 for the subtractions); with
  `CMaths::Min` our rows had the argument's own columns and Maths.h rows. That removes 15 of the 17 places where our
  row structure (line-0 or not, where rows start) differed from the original's; the other two are the boost add (see
  Learned) and the gear-down test. `MIN(x, 1.0f)` and `MIN(1.0f, x)` give the same bytes, rows and DWARF on both
  builds (one `vmin`); PC's order was taken.
- Same function, from Android's columns: the cheat multipliers are `fCheat *= TRANSMISSION_AI_CHEAT_MULT;` and
  `fMult *= TRANSMISSION_NITROS_MULT;`. The original's rows put the store at 262:11 and the load at 262:14 (and the
  nitro load at 264:13): three columns after the operator, which is `*=`, not `=`. Same bytes.

## Learned

- #2521's open question (the add at line 0): a statement after the boost chain that leaves no code is all it takes.
  With `fScale = 1.0f + K * fMult * fMult;` in each arm and then `fMult = 1.0f;` (or even `fScale = fScale;`, or
  `fMult = fMult;`) after the chain, the function is byte-identical, every location list matches (`dwcmp
  --loclists`) and the add's row is line 0 as in the original. A load and store of an alloca keeps the chain's end
  block until SROA, as the #2526 journal predicted. The MIN macros don't bear on it: they leave the boost section's
  bytes and rows as they were.
- Which statement the original has there isn't decided by Android's binary: line counts fit several layouts, and
  moving the later `fMult = 1.0f;` there (leaving fMult unset on the other paths, which `fMult *= NITROS` then reads)
  gives the same code too, as LLVM folds the undefined value away. Not adopted; noted in the function's comment.

## Decided

- #2537's argument order follows PC (`MIN(1.0f, x)`); Android can't tell.
- The boost chain stays as #2526 left it (the add on its own line) until the statement after the chain is known.

## Next

- Transmission's other row difference (0x80 in the function, the gear-down `else if` at original line 158) and the
  block the original declares fMult, fScale and fVal in (`dwcmp --scopes`: a block from line 231 to the speed-limit
  tests) are left for its intent issue. `MAX_SPEED_LIMIT_RANGE` is a plain `float` in the original's DWARF with no
  location (ours: `const float` with a constant).
