# 2026-10-30: CBike::ProcessControl drafted (chunk #185)

**Done:** `CBike::ProcessControl` (12244 bytes, the unit's last undrafted function) is drafted from the binary in
`wip/Code/Vehicles/Bike.cpp`, with its function statics `fThrust` and `WheelState[4]`. A helper agent drafted it on a
scratch copy. It is 12264 bytes (idiff 0.79), and every call target appears as often as in the original. The unit is
59/69, and no other function changed.

**Learned:**
- `WHEELIE_STEER_MOVE_FORCE_MULT`, `WHEELIE_STEER_LEAN_ANGLE_MULT` and `STOPPIE_RUDDER_EFFECT_MULT` are named locals
  with folded values: 0.01, -0.1 and -0.05.
- The PLT call at line 3267 is `CCarCtrl::ScanForPedDanger(this)`. `VehicleDamage(0, 0, NULL, NULL, NULL,
  WEAPONTYPE_RAMMEDBYCAR)` runs every frame.
- The line table has no Maths.h rows for the wheel-count decay, which fits the MAX macro (+18 instructions aligned).
- The binary has some odd details, kept as written:
  - The ground-physical test reads `GetIsInSafePosition()` and then calls `SetWasPostponed(true)`.
  - The rear-axle offset mixes `.y` of one row with `.z` of another.
  - The bump shake only applies to wheel 0.
  - The front pitch angle uses the time step on the rear-first path only.

**Next:** the original's stack frame is 8 bytes larger (an unidentified address-taken local?). After that, the two
if-conversions and the wheelie-damping block layout noted in the file's first comment.
