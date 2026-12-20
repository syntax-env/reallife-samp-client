# 2026-10-23: Code/Weapons BulletInfo.cpp from source, ShotInfo.cpp in wip (#197)

**Done**

- `src/Code/Weapons/BulletInfo.{h,cpp}`: all 5 functions match (with `pTempStrings`, whose first string, "Head",
  the linker merged into an earlier object's strings).
- `wip/Code/Weapons/ShotInfo.cpp` (header `src/Code/Weapons/ShotInfo.h`): 4 of 5 match; `Update` is 4 bytes longer
  because of the nearby-peds loop's block layout (the file's first comment).
- `WEAPONINFO_EXPANDS` is `0x80000`, not `0x40000`: `CShotInfo::Update` grows the shot's radius on bit 19
  (`CShotInfo::AddShot` tests bit 17, `WEAPONINFO_RANDSPEED`, and `Update` bit 16, `WEAPONINFO_SLOWSDOWN`). What
  bit 18 means is unconfirmed (nothing decompiled uses it yet).
- `CHeli::TestSniperCollision` declared in `Heli.h`.

**Learned**

- Free-slot searches in these units test the slot before the bound (`while (a[i].active && i < N)`), which is
  what keeps the original's loop unrotated (`docs/symptoms/search-loop-bound-tested-second.md`).
- A call picking another call's argument is an if/else of two calls in the source
  (`docs/symptoms/argument-call-picks-callee-argument.md`); a vector difference computed into a local keeps its
  loads before a later call (`docs/symptoms/vector-difference-local-loads-before-call.md`); an else-if equality
  chain's compares came out reversed (`docs/symptoms/else-if-equality-chain-reversed.md`).
- Locals declared `CVector a, b;` got stack slots in declaration order once swapped (`vecStartCoord, vecEndCoord`),
  though the DWARF lists them the other way.
- The DWARF's per-function locals (`tools/locals.py`) named the shapes: `vecPedPos` is a difference, not a position;
  `pHitEntity` is initialised once before the loop, so a bullet that misses keeps the previous hit.

**Next**

- Explosion.cpp and ProjectileInfo.cpp (the rest of #197); ShotInfo's `Update` loop layout.
