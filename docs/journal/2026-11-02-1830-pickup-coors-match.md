# 2026-11-02: CreatePickupCoorsCloseToCoors matches (#1196)

**Done**

- `CPickups::CreatePickupCoorsCloseToCoors` matches from source, so `pickups.o` builds without rows in
  `config/nonmatching.csv` (52/52 functions). The fix is a dead `Temp2 = PickUpCoors;` before the real `Temp2 = ...`.
- New symptom: `docs/symptoms/dead-store-keeps-loads-for-reassociate-rank.md`.

**Learned**

- The row's note (one more unmovable between `cosf` and `FindGroundZFor3DCoord`) didn't fit the IR Reassociate sees:
  in the `bOnGround` block `Temp.x`/`Temp.y` are still loads (the copy from `StartCoors` is stored as `i32`, which
  EarlyCSE can't forward to float loads), so they set the sum's rank and the loop body's calls don't matter. Only
  `Temp.z` was forwarded (from the float store of `Temp.z += 0.3f`). Any memory write between that store and Temp2's
  line keeps z a load too, and the ranks tie. The original's lines 3763-3764 have no line-table rows, which fits a
  dead store DSE removes after Reassociate.
- Which value the dead store assigned is unconfirmed: `Temp2 = Temp;` and `Temp2 = StartCoors;` give the same code.
- The original's columns on the `Dist` line fit `FindPlayerCoors()` with a default argument (ours passes `-1`;
  `player.h` declares no default) and `)*(` without spaces. Same code either way.
- On a machine with LLVM 14's `llvm-dwarfdump` (not the devenv's), `tools/lines.py` prints no lines: LLVM 14's line
  table has no `OpIndex` column, so its `ROW` regex doesn't match (a regex with that column optional works).

**Next**

- Nothing left in #1196.
