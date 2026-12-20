# 2026-10-24: Code/Vehicles Planes in wip (#189)

**Done**

- `wip/Code/Vehicles/Planes.cpp`: 34 of the 36 functions written match: the constructor and destructor,
  `ProcessControl`, `VehicleDamage`, `BlowUpCar`, `FindPlaneCreationCoors`, the gear, door and fix helpers, the
  ambient plane counting and switches, the header's inline virtuals. `ProcessControlInputs` (16 bytes longer) and
  `DoPlaneGenerationAndRemoval` (12 bytes longer) don't match yet, and `ProcessFlyingCarStuff` and `PreRender`
  aren't written; the file's first comment has the details.
- `Planes.h` has the class's virtuals (`SetUpWheelColModel` and `BurstTyre` inline). Header additions:
  `CCollision::CheckCameraCollisionBuildings`, `CPlane` as a friend of `CCamera` (it reads `m_cameraMatrix`).

**Learned**

- Two new symptoms: `zero-stores-merged-where-original-interleaves` and `and-condition-order-decides-outer-select`.
- `CPlane::VehicleDamage` walks four bouncing panels although `CAutomobile` has three: the fourth reads
  `ChassisDoor`'s first field. Keeping the original's bound (`i < 4`) is what matches.
- The weapon-damage branch is laid out first only with `if (fImpulse != 0.0f)` (weapon) before the collision branch,
  although the line table puts the collision code first; the constant island in the middle of the function follows
  from that layout.
- `sinf`/`cosf` calls (readnone with `-fno-math-errno`) can be emitted in either order: the DAG scheduler reorders
  them, so the order of `Sin`/`Cos` in the source doesn't decide it.

**Next**

- Planes' `ProcessFlyingCarStuff` and `PreRender`, then the two functions above.
