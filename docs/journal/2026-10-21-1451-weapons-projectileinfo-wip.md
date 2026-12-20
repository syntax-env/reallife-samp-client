# 2026-10-23: Code/Weapons ProjectileInfo.cpp in wip (11/13) (#197)

**Done**

- `wip/Code/Weapons/ProjectileInfo.cpp`: every function decoded; 11 of 13 match. `AddProjectile` (+8 bytes) and
  `Update` (-4 bytes) differ in register allocation and stack layout (the file's first comment).
- `src/Code/Weapons/ProjectileInfo.h` has the whole class and `gaProjectileInfo`; `Radar.h` gains `eBlipDisplay`,
  `SetEntityBlip`, `ChangeBlipColour` and `ChangeBlipScale`.

**Learned**

- `RemoveNotAdd` is an if/else-if chain, not a `switch` (a switch becomes a `tbb`; the chain keeps compares in the
  order satchel, molotov, grenade, rockets).
- `RemoveProjectile`'s grenade and freefall-bomb cases are separate cases with identical bodies (merged by clang into
  a block whose loads aren't paired into `ldrd`), not one case with two labels.
- A camera's `Front`/`Up` copied into a matrix are component assignments (`mat.xy = Front.x; ...`): the original copies
  them with integer `ldrd`/`stm` (`docs/symptoms/vector-copy-three-word-ldm.md`); `CrossProduct` takes `Up` first.
- New symptom: `docs/symptoms/select-from-if-else-pair.md`.

**Next**

- #197's remaining unit is ShotInfo's and ProjectileInfo's leftovers in wip; the chunk's other units are done.
