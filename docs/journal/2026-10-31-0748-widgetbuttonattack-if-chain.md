# WidgetButtonAttack matches: the weapon "switch" is an if/else-if chain (#51)

## Done

- `Code/FrontEnd/WidgetButtonAttack.cpp` moves to `src/` (22/22): `GetTextureName` (and `Update`, which inlines it)
  was a `switch` that always became a lookup table of strings; the original is an `if`/`else if` chain of `==` tests,
  each re-reading `pPlayer->GetWeapon()->GetWeaponType()`, inside `if (CPlayerPed *pPlayer = FindPlayerPed(-1))`
  (the DWARF's lexical block for `pPlayer`). That closes chunk #51.

## Learned

- A chain is merged into a switch only after the lookup-table pass (once GVN has removed the repeated loads), so it
  keeps a jump table. The string hoisted before the `tbb` is the first test's (only that position matched among the
  25 tried); the rest of the order came from the original piece's `.rodata.str1.1` (strings are emitted in order of
  first use) and agrees with the literal pool (its reverse). `docs/symptoms/string-switch-jump-table-is-an-if-chain.md`.
- Not explained: the merged switch's location is 43:6 in the original (ours: the first `||`'s column); the source's
  layout (line breaks, indentation) is unknown, and lines don't change the code.

## Next

- Chunk #57 (Frontend_PC.cpp) in the same session, if it closes.
