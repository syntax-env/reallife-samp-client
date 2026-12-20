# 2026-11-01: Code/FrontEnd closes: Menus.cpp and MenuSystem.cpp build from src/ (#60)

**Done**

- `Code/FrontEnd/Menus.cpp` (no code: only `sMenuScreen aScreens[51]`, Menus.cpp:34) is in `src/`: the table is
  written out from the original's `.data` (0x6ab480, 51 screens of 0xe2 bytes) with `Menus.h`'s existing layout
  (names ours). Every name is NUL-padded and the last byte of each entry is always 0, so plain initialisers
  reproduce it; `make` was identical on the first try (the piece's `.data` is 0x2d08 bytes with alignment 16, ours
  0x2d06 with alignment 2: the linker lays both out the same).
- `Code/FrontEnd/MenuSystem.cpp` moved from `wip/` to `src/`, 29/29: `CMenuSystem::DisplayStandardMenu` (2384 against
  2388) matched by nesting the second `if (MenuNumber[id]->Item[Column][count][0])` (the one that prints the item)
  inside the first one's block, after the colour choice. The line table says so: line 557's test is at column 8
  (depth 3), line 594's at column 9 (depth 4), and the first test's false edge in the original goes straight to the
  column loop's latch. `Display` matched with it (its branch target).

**Learned**

- The `y` register difference the draft's comment described (kept in r10 from the entry through the border loop in
  the original, split in ours) came from the CFG further down, not from the border block: `-debug-only=regalloc`
  showed `y` coalesced into one interval and then region-split by the greedy allocator, whose costs depend on the
  whole function. The tell was elsewhere: the colour block's tails merged differently (two `CRGBA`/`SetColor` tails
  in the original, one in ours), the hoisted GOT loads came out in another order, and the first test's false edge
  went to another block. `docs/symptoms/repeated-test-nested-in-the-first-ones-block.md`.
- The colour chain's columns (lines 568/572 and 582/586 of DisplayStandardMenu have their `if` at the same depth as
  the `else` before them, so the original probably wrote `else` on a line of its own) don't change the code
  (**unconfirmed** that they compile the same: the draft keeps `else if`, and it matches).

**Next**

- Chunk #60 has every unit in `src/`.
