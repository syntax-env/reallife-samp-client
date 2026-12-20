# 2026-11-15: PC forms, wave 25 (population, palquant): #2630, #2631, #2632

## Done

Checked the PC 1.0 build's forms for `CPopulation::AddToPopulation` and palquant's `CountLeafs` against Android's
binary. Everything was adopted: `make` and `make ARCH=arm64` stay identical, and the DWARF gets better or stays as
it was (`dwcmp -a --types --inlined --scopes --loclists`).

- #2630 `AddToPopulation`: the rest of the function is now a block under
  `if ((ms_nTotalPeds < MaxNumPeds) || bMoreCopsNeeded)`, with no early `return false`. The code is the same. The
  lexical block the original has (+0x268..+0x38a, holding `fMinR`..`fMaxRClose`) now shows up in ours with the same
  ranges, and `scope!`/`block missing` for those four locals are gone. The line table has rows at the same addresses
  as before. The parentheses come from the column: the original's `||` row is 1331:35, one tab in, and with clang
  counting a tab as one column only `((...) || ...)` puts the `||` at 35 (without them it would be at 33).
- #2631 `AddToPopulation`: plain bool tests (`!FindNewPedType`, `!IsPositionClearForPed`, `IsSphereVisible(...) &&`,
  `!bGoAhead`), FBI/SWAT/ARMY as an if chain in place of the switch, and `bool bGoAhead = true;` with no `else` arm.
  Each one gives the same code on both builds. `bGoAhead`'s location list goes from none to `const=1` (the original
  has `=1 =0`). Nothing else in the DWARF changes.
- #2632 `CountLeafs`: one `return n;`, with `int n = 0, i;` (both locals stay on the declaration line, as the
  original's DWARF has them) and `n = 1` for a leaf. The code is the same. All three epilogues move from the closing
  brace (column 1) to the `return n;` (column 5), which is where the original has them (704:5). `n`'s location
  list and DWARF order now match the original's too (`=+0 r0`, `n, i`).

## Learned

- When every epilogue's row sits on the closing brace, the source has more than one `return`. When they sit on a
  `return` statement, there's a single return that the other paths reach through a variable (#2632).
- After a block is re-indented, `dwcmp` can flag `call moved` for calls that didn't move: it estimates our line
  from the line offset, and re-wrapped lines shift that offset. To check, compare the line table's row addresses
  before and after the change.

## Decided

- PC's sunbather test (`bGoAhead = false;` where Android returns) gives the same bytes and the same DWARF on
  Android. It wasn't in these issues, so Android keeps its `return`.

## Next

- `bGoAhead`'s location list is still `const=1` against the original's `=1 =0`.
