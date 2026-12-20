# Signedness cleanup: four FAKEMATCHes replaced

## Done

- The four FAKEMATCH workarounds that cast a signed narrow field to unsigned (or reordered a chain against the line
  table) to get the original's zero-extending load are gone; each function still matches:
  - #539 `CTaskInteriorUseInfo::CreateNextSubTask` (`wip/Code/Task/TaskInterior.cpp`): the
    `switch ((uint8)m_pInteriorInfo->type)` is an `if`/`else if` chain on `type == N`, one line per test and body
    (the original's case bodies are two lines apart, 814 then 816).
  - #542 `CTaskSimplePlayerOnFoot::PlayerControlZelda` (`wip/Code/Task/TaskPlayer.cpp`): the
    `switch ((uint16)...Mode)` whose listed cases do nothing is `if (!(Mode == 7 || ... || Mode == 51))`.
  - #570 `CPopulation::ArePedStatsCompatible` (`wip/Code/Peds/Population.cpp`): `(UInt32)pedStat < PEDSTAT_GANG1`
    is `pedStat == PEDSTAT_PLAYER || ... == PEDSTAT_FIRE` (the four stats below `GANG1`), in the condition's
    alternating `pedStat1`/`pedStat2` style; LLVM folds them to the original's unsigned range check.
  - #575 `CFont::Initialise` (`wip/Code/Core/Init_overlay.cpp`): the code was already right. The FAKEMATCH assumed the
    line table's both-compares-on-line-1700 meant a `switch`, but our build shows the Japanese-first `if`/`else if`
    chain folded into a switch that keeps the first test's line for both compares and tests the values in order
    (5, Russian, before 6, Japanese), exactly as the original. The tag is now a plain comment.

## Learned

- A narrow signed field tested with `==` (an `||` chain, or an `if`/`else if` chain) is loaded zero-extended; a C++
  `switch` on it sign-extends. The chain-to-switch fold keeps the first test's line and lowers in value order
  (added to `docs/symptoms/int16-compare-chain-loads-unsigned.md`).
- A plain `switch` on `m_PrefsLanguage` (either case order) still loads `ldrsb`, so it wasn't the original's form.

## Next

- Close #539, #542, #570 and #575 once this merges.
