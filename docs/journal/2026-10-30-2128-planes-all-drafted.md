# 2026-10-30: Planes.cpp fully drafted (chunk #189)

**Done:** the last two functions of `wip/Code/Vehicles/Planes.cpp` are drafted from the binary, both the original's
size: `CPlane::ProcessFlyingCarStuff` (2980 bytes, idiff 0.85, register allocation only) and `CPlane::PreRender`
(5020 bytes, idiff 0.996; drafted by a helper agent on a scratch copy). The unit is 34/38.

**Learned:**
- ProcessFlyingCarStuff's tuning constants (`PLANE_THROTTLE_DAMAGE_MULT`, `PLANE_YAW_DAMAGE_VAR`, ...,
  `HARRIER_HOVER_THRUST_MULT`) are DWARF variables with neither a location nor a constant value: function-local
  `static float`s that are never written, which GlobalOpt folds and deletes. Their values come from the folded
  constants (e.g. `1.0f - 0.8f` shows up as 0.19999999).
- `PLANE_DAMAGE_WAVE_COUNTER_VAR` is declared at line 633, just before ProcessFlyingCarStuff (the draft had it with
  the other `PLANE_DAMAGE_*` globals before VehicleDamage); it now sits there.
- The damage loop reads a fourth bouncing panel (`BouncingPanels[3]`, past the 3-entry array into ChassisDoor), as
  the original does.
- Writing `CTimer::GetTimeElapsedInMilliseconds() * GetRandomNumberInRange(...)` (the timer first) lets the time step
  loaded for the early return be reused across `rand()`; the other order reloads it (20 bytes).
- PreRender (helper's findings): the angle constants only round right as `X * PI / 180.0f`; the clamps are the
  MIN/MAX macros; the Hydra nozzle code passes the frame's RwMatrix itself to `operator*(const CMatrix&, const
  CMatrix&)`, kept as a cast.

**Next:** both new functions are same-size near-misses (see the file's first comment); ProcessControlInputs and
DoPlaneGenerationAndRemoval are older.
