# Control closing pass 2: pathfind, pickups, part of carctrl

Wave 19's second closing-pass agent for Code/Control (#1558 pathfind, #1561 pickups, #1551 carctrl).

## Done

- **pathfind (#1558, PR #2293)** and **pickups (#1561, PR #2307)**: dwcmp `-a --types --inlined` and cuenums clean but
  for location-list/order hints, every function read; names ours for pathfind's region geometry, hash table, dynamic
  link blocks and interior builder limits.
- **carctrl (#1551, part)**: cuenums clean (`BILLS_EXTENSION_LIMIT` in the wheel-ratio tests), FlyAIPlane's statics
  non-const as the DWARF has them, `int32` typedefs, DealWithBend_Racing's `SteerIn` local (an earlier comment said
  the DWARF had none: it has, at line 8823).

## Learned

- **`__cxx_global_var_init.N`'s numbers come from the module's unique-name counter**, which string literals (`.str.N`)
  share. A `_GLOBAL__sub_I_*` whose calls dwcmp reports as `.4`/`.6` against the original's `.3`/`.5` means one more
  uniqued name before them in ours: in pathfind, the printf string of CheckGrid's stand-in (#697). Empty initializers
  (a global with an empty inline constructor) still take a number though they leave no code.
- **A big restructure from the line table can match first try** when the columns pin it down: DoPickUpEffects' early
  return (`if (((CObject *)pEntity)->m_nObjectFlags.bDoPreRenderButDontRender)` at 2181:6, the member at column 43)
  and UpdateStreaming's block under the time test (the `||` at 6093:17 is right after `bForceLoad`, so no `!`), the
  stores at 6103:36 / 6104:45 being nested loops LoopIdiom turns into the same memsets.
- A local's location list says where an unread flag was set: DoPickUpEffects' `bShine` is `=0` from the prologue and
  `=1` from the end of the camera-mode branch on.

## Next

- carctrl: see #1551's Released comment (CarRating's values, the unread steering/weaving/heli/convoy code, the hints).
