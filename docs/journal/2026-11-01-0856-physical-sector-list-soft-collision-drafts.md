# 2026-11-01: Physical.cpp: ProcessCollisionSectorList and ApplySoftCollision(CPhysical*) drafted (chunk #128)

**Done:** `wip/Code/Core/Physical.cpp` from 56/64 (#1050) to 56/66: two of the three undrafted functions are drafted
from the binary and compile with `clang.exe`; nothing new matches yet.

- `ProcessCollisionSectorList` (5264 bytes, ours 5428; `tools/idiff.py` ratio 0.25). Every branch was read from the
  binary in address order and checked against the line table. The list loop is `while (count--)` with `count = 4`
  over a switch (buildings, vehicles, objects, peds; `pList` starts NULL); the jump table's case 0 is the loop exit,
  where the function returns `bReturnTrueAtEnd`. Entities that aren't touching clear the no-collision vehicle links
  (4861-4864). Buildings, and entities with `bInfiniteMassFixed` or `bForceBuildingCol`, go through
  `ApplyCollisionAlt`/`ApplySoftCollision(CEntity*)`, with friction rules for boats (base type 5), trains, wrecked
  and parked vehicles and model 441, then the averaged speed increments and the player-car torque friction. Physical
  entities go through the four `GetHasContacted` cases (as in the SimpleCar version, plus soft collisions counted in
  `nNoOfSoftCollisions`), then `KillPedWithCar` and `ObjectDamage`. `tools/dwcmp.py` showed `MAX`/`ABS` macros (no
  `CMaths::Max`/`Abs` in the DWARF) and `CPhysical::GetMatrix` on the entity. What's left: a frame 8 bytes larger,
  and float constants kept in other registers.
- `ApplySoftCollision(CPhysical*)` (5496 bytes, ours 5316; ratio 0.48): the mass multipliers (10 for peds, a heavy
  vehicle factor for the player against an abandoned or wrecked vehicle), the static-entity path (object uprooting,
  glass, fire hydrant and parking meters, havoc and stat 125 for other entities) and the four ped/non-ped cases
  (`Va`/`Vb`/`Vcog`/`E`, the `bForceSecondPedResponse` for PED_FOLLOW_PATH, `ApplyFrictionForce` with
  `bNoMoreCollisionTorque`, the safe-position speed flip). `GetHasHitWall()` and `GetUsesCollision()` are read
  directly in two places (no inlined call in the DWARF there), and the friction forces are `-0.3f * vecForce`.
- `ApplyCollision(CPhysical*)` (7148 bytes) isn't drafted: its structure is noted in the draft's first comment (the
  same locals and four cases as `ApplySoftCollision(CPhysical*)`, different set-up and static paths).

**Learned:** for a function this size, reading the disassembly in address order with only the game file's line
changes marked (header lines in brackets, vector loads dropped) was enough to follow the control flow; sorting by
source line loses it.

**Next:** draft `ApplyCollision(CPhysical*)` starting from `ApplySoftCollision(CPhysical*)`'s cases; then the two new
drafts' frames and register choices; `ApplySpeed` and `PositionAttachedEntity` are as #1050 left them.
