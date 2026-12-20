# 2026-10-30: Frontend_PC DrawControllerSetupScreen matches (#57)

## Done

- `CMenuManager::DrawControllerSetupScreen` matches: `wip/Code/FrontEnd/Frontend_PC.cpp` is at 18/20.
  `make` is identical (the draft isn't linked). No FAKEMATCH.
- `DrawControllerBound` went from 1932 to 1944 bytes (the original has 1948, idiff ratio 0.72 to 0.87). The block
  layout now agrees, and only the row-Y induction variable is left. `CheckRedefineControlInput` is unchanged
  (same size, a zero kept in a register).

## Learned

- The setup screen's row loop needed a second `uint8` counter, `ypos`, which the DWARF lists with
  `const_value 0` like `i`. It steps with `i`, and IndVars merges the two. Its uses zero-extend the counter in their
  own blocks (`uxtb` + `smlabb`), where uses of `i` take the `i32` phi that loop rotation makes from the header's
  `zext`. Editing the IR to give those uses fresh `zext`s matched first and showed the target. Symptom:
  `docs/symptoms/second-counter-zero-extended-per-block.md`.
- `DrawControllerBound`'s DWARF has the two loop variables' names swapped against what they hold:
  `OptionProcessing` is the counter (R10) and `OptionToDisplay` holds the action (SP+88). The draft now follows
  the DWARF. Line 1069's column says the loop is a `while`, and line 1291's says `OptionProcessing++`. `FEC_QUE`
  goes through `NoOptionSetText` (its only location), and `TimeForFlash = 1500`.
- The layout difference there was a CFG difference. The original's `-2` branch reaches the `FET_EIG` test, which
  our `else if` didn't allow. Symptom: `docs/symptoms/path-reaches-a-test-the-source-skips.md`.
- What's left in `DrawControllerBound` is LSR's choice of base. It picks `StartingYPos` where the original has
  `StartingYPos + 1`. Every SCEV-identical rewrite of `TopBox` and `CurrentYPos` gives the same choice, and so do
  the casts, the `NewLineSize` switch shapes and IR-level reassociation fed to the backend alone.

## Next

- `DrawControllerBound`: find what makes LSR base the IV on `StartingYPos + 1`. It might be another use of the
  IV value, or a different `NewLineSize` stride type (an `i8` phi kept narrow).
- The `FET_EIG` condition is a stand-in, and the wip comment gives the alternative. Settle it once the function
  matches.
- Then `CheckRedefineControlInput` can go in `config/nonmatching.csv`, and the unit can move to `src/`.
