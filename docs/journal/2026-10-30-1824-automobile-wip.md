# 2026-10-30: Code/Vehicles/Automobile.cpp drafted (chunk #184)

**Done:** all of `CAutomobile`'s unit (74 KB) is drafted in `wip/Code/Vehicles/Automobile.cpp`; 130 of its 133
functions (its own plus the header inlines and weak copies it emits) match. Same method as `Vehicle.cpp`: a skeleton
with every function stubbed in source order and every global, `.data` value and file-scope tuning constant at its DWARF line
(`.data`/`.bss` came out in the original's order from the start), ten helper agents drafting source-line segments in
scratch copies, a script merging each function's chunk from its owner (headers merged as patches), then round-two
helpers on the near misses against the merged unit, where callees are real. What's left is in the file's first
comment.

Header changes: `CDamageManager()`, `CBouncingPanel()` and `CEventVehicleDamageCollision`'s constructor and destructor
are inline (the original has no out-of-line copies; the DWARF shows them inlined); the anonymous DWARF enums
`DT_DOOR_*`, `DT_LIGHT_*`, `DT_PANEL_*` (DamageMgr.h), the vehicle-creator enum (Vehicle.h:109), `ADHESION_GROUP_*`
(SurfaceTable.h) and `PLTYPE_*`/`FOGEFF_*` (pointlights.h); `handlingMgr.h`'s and `Automobile.h`'s file-scope constants
(`G_fGravity`, `GAME_VELOCITY_CONST`, `GAME_AIR_RESISTANCE_MASS`, `nNumWheels`, `BILLS_EXTENSION_LIMIT`);
`friend class CAutomobile` in `CColPoint`; `CCarCtrl::ReconsiderRoute`.

**Learned:**
- Compare columns in the line table give a condition's operand order even where clang tests the operands in another
  order (`llvm-dwarfdump --lookup=ADDR` for one instruction, `llvm-symbolizer --output-style=JSON` over a range). This
  closed SetDoorDamage, ProcessBuoyancy, PreRender's exhaust test, three of ProcessControl's conditions and got
  VehicleDamage to 0.99.
- `DW_AT_call_line` of inlined subroutines says which line (so which `if`) an inlined call is written on:
  ProcessCarWheelPair went from 0.82 to a match on it.
- Several functions the defsites list calls "inline" (`ReduceHornCounter`, `StopNitroEffect`, `IsInAir`,
  `SetTaxiLight`, `PlayHornIfNecessary`, the destructor) are GLOBAL out-of-line functions clang inlined on its own:
  defining them `inline` drops the out-of-line copy.
- Stubs distort callers in three ways: an empty one is inlined away, a constant-returning one is folded into the
  caller, and an in-file noinline one that ignores its arguments stops being passed them. Measuring stubs must use
  every parameter in an opaque call.
- A call and its argument setup on line 0 means the original wrote the call in both branches and clang merged them
  (TankControl's `AddExplosion`).
- `MAX(lo, MIN(hi, x))` (the macros) repeats a compare, the shape of PreRender's combine clamp; one shared column across
  a clamp is a macro.
- Original quirks kept: the bouncing-panel search in SetBumperDamage/SetPanelDamage loops 4 times over 3 panels;
  PopDoor/PopPanel compare the frame index with door/panel enums; TankControl's inner `ShotOrigin` shadows the outer
  one; ProcessCarWheelPair's burnout `ApplyTurnForce` has force and point swapped; DoNitroEffect creates the second
  exhaust's effect on `!inWater1`.
- New symptoms in `docs/symptoms/` (compare columns, inlined call lines, the MAX/MIN clamp, declaration order and loop
  rotation, a ternary between member loads, GetModelIndex against m_nModelIndex).

- **The host's `qsort` matters (unconfirmed which one exactly).** `UpdateWheelMatrix` (2112 vs 2064) resisted every
  source shape; with an MSVC-CRT-style `qsort` loaded into `ndk-clang` (`LD_PRELOAD`,
  `experiments/host-qsort/msqsort.c`) the unchanged source matches, and so does the whole unit: with this unit
  compiled that way from `src/`, `make` printed `identical to the original`. LLVM's `array_pod_sort` is the host's
  `qsort`; the original was built on Windows (unstable sort), ours runs on glibc (stable mergesort); the sort that
  matters is of 16-byte records, probably instcombine's PHI slicing, which sets a use-list order that jump threading
  then depends on. Compiling all 618 other `src/`/`wip/` units with the preload changed none of them. Verify against
  the real thing by running the Windows NDK r15c `clang.exe` under wine.
- A line-0 call with its argument setup means the source had the call in both branches (TankControl); a dead
  `DotProduct` statement still changes Reassociate's operand order (VehicleDamage's rear bumper); an `else continue;`
  decided ProcessSuspension's register allocation through jump threading.

**Decided:** the unit stays in `wip/` (three functions short without a toolchain change). Shapes marked FAKEMATCH:
SetTowLink's and ProcessEntityCollision's declaration orders (against the DWARF), MakeTyresMuddySectorList's six
per-case pointer copies (not in the DWARF), UpdateMovingCollision's 1229 and ProcessControl's 6016 conditions,
VehicleDamage's 3186 test, ProcessControlInputs' getters, SpawnFlyingComponent's `zz` and OpenDoor's
HideAllComps/ShowAllComps calls (for the function layout). The cleanup issue listing them is proposed in the PR
(creating it was refused in this session).

**Next:** decide on the host `qsort`: confirm the Windows `qsort` (wine and the Windows NDK's clang), then either load
it in `tools/cc.sh` (and CI) or keep the three functions out; with it, `Automobile.cpp` moves to `src/` and #184
closes. Then the FAKEMATCH cleanups.
