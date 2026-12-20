# 2026-10-30: TaskCarUtils.cpp closer pass (#171, 37 of 41)

Closer pass on #171. The `wip/` draft went from 36 to 37 of 41 matching functions; the chunk stays open (three
functions still differ in size).

Done:
- `CCarEnterExit::IsClearToDriveAway` (same size, one `vmul` with swapped operands): the DWARF's declaration lines
  give the order: `const CVector &vCentre = vehicle.GetPosition();` (1305) before `CVector vDir` (1306) and the
  scale (1307), then `CColPoint colPoint;` (1309) and `CEntity *pColEntity = NULL;` (1310), with the line of sight
  from `vCentre + vDir` to `vCentre`. A `CVector vCentre` copy is 16 bytes longer.

Tried without success (in the draft's first comment): `IsVehicleStealable` (same size). The DWARF names its parameter
`vehicleToSteal`, has a local `const CVehicle &vehicle`, and nests upsideDownCarChecker and pPedGroup in lexical
blocks, so the later tests are nested `if`s; the nested forms tried get the original's branch for the inlined
IsClearToDriveAway test but keep the result in a register (400 bytes).

Left: `CTaskUtilityLineUpPedWithCar::ProcessPed` (88 bytes, NEON slerp), `GetNearestCarPassengerDoor` (84 bytes),
`GetPositionToOpenCarDoor` (4 bytes), `IsVehicleStealable` (same size). Not attempted further this session.
