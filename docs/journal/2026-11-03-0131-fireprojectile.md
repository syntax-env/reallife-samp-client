# 2026-11-03: FireProjectile's pTargetEnt reload stays (#1265)

**Correction (2026-11-03):** the spill tie described below was downstream of an incorrect camera-mode
case list. The source also accepted MODE_CAMERA (46), which the original's jump table rejects. Removing
that extra case matches the entire function; see [2026-11-03-1546-fireprojectile-camera-switch.md](2026-11-03-1546-fireprojectile-camera-switch.md).

**Done**
- `CWeapon::FireProjectile` still doesn't match; its row in `config/nonmatching.csv` stays, with a new note.
- One DWARF-backed change that leaves the code identical: the rocket type's if/else
  (`FireWeaponType = WEAPONTYPE_ROCKET_HS` / `WEAPONTYPE_ROCKET`) is braced. The original's select and compare are at
  `1998:3`, five lines after `vecStart = *pPosn` (1993). That's the then block's closing `}`. Unbraced, ours put them
  on the then statement. Braced, clang gives the then block's branch the `}` location, and the select SimplifyCFG
  makes there keeps it. The lines 1995-2003 then fit if / `{` / statement / `}` / else / `{` / statement / `}` / blank.

**Learned**
- The reload is a near-tie in greedy's spill placement. The edge bundle after the grenade/satchel test's first block
  (BB#48 in `-debug-only=regalloc`) also covers the second compare block and both successors (RemoveNotAdd, the ped
  test). One reload at the test (ours) costs f48. Reloads at the ends of the two successors (the original's) cost
  f50 + f51, which equals f48 whatever the branch weights. The Hopfield network has both outcomes as fixed points,
  so the CFG's numbering and the order of the updates decide which one wins.
- IR round trips (`-S -emit-llvm`, then `tools/cc-debug.sh --c x.ll`) didn't flip it with any of these:
  - `__builtin_expect` on the test, or the switch SimplifyCFG builds from it written as two `br`s;
  - moving any block of the LOS-fail/rocket region (blocks 40-53) after any other (124 of
    the 208 moves give valid IR);
  - an extra join block (kept by `llvm.donothing`) for the LOS-fail paths, or for subsets of them.
  Some of these change the layout, but none moves the reload.
- Source variants with dead or extra statements in the grenade region (`vecStart = GetPosition();` before the
  real one, `vecEnd = *pPosn;` after the chain) add code and keep the reload too.
- The original's columns differ from ours only through its compact spelling. `2122:41` is `&&` in
  `\t\tif(FireWeaponType!=WEAPONTYPE_GRENADE && ...`, and `2136:44`/`59` are the same for the rocket `else if`.
- The original has lines our source doesn't: 2126 (between the ped block's `{` and `vecStart = ...`), one around
  2133-2135, two between 2113 and 2118, and four in the HS missile `else` blocks (2055-2070). None of them leaves a
  row on armv7 or arm64. They're probably comments, but a codeless statement there can't be ruled out.
- Searches over recompiled `.ll` files need idiff's ratio read carefully. A recompiled `.ll` with the same code
  reports 0.992 instead of 0.997 because the function's offset in `.text` changes the absolute branch targets idiff compares.

**Next**
- #1265: what's left is the tie-break. Leads: the four extra lines in the HS `else` blocks (a statement there would
  change the blocks before the region and so the bundle numbering), and whatever sits on line 2126.
