# 2026-11-06: Camera.cpp's enums and dwcmp list (closing pass, part)

## Done

- `Camera.cpp` (#1590): cuenums goes from 13 to 4 enums only in the original. Now named: `FRUSTUM_*` in
  `CalculateFrustumPlanes`, `WO_CW`/`WO_CCW` for the mirror's winding order, `WHEEL_MS_UP`/`DOWN`,
  `HF_HYDRAULICS_INSTALLED`, `TARGET_FLIGHT`, `DRIVEBY_AI_ALL_DIRN`, `BIG_MESSAGE_WASTED`,
  `const int N = CEntityScanner::MAX_NUM_ENTITIES`, `GCOMMAND_*` in `TaskAttack.h`'s `CTaskSimpleUseGun` inlines
  (which also gives `PlayerPed.cpp` its `eGunCommand`). `LOOKING_*`, `ZOOM_ONE`/`ZOOM_ZERO`, `BONETAG_SPINE1` and
  `SCRIPT_ZOOM_*` replace their numbers too.
- dwcmp `-a --types --inlined`: the non-OK functions go from 34 to 14. The fixes: local names (`CurrentShakeForce`,
  `fBarHeight`, the unused `screenRect`), the 30 function-scope statics are now `static float`/`static bool` instead
  of `const`/`TweakFloat`, LookBehind's unused `gLookBackZModColMod*` statics and `zColMod*` locals, `femalePartsOffset`,
  `blur_delta`, raw members where the original has no accessor (`m_pRwObject`, `bUsesCollision`, `m_nModelIndex`,
  the camera matrix's forward), `MIN`/`MAX` macros where the original has no `CMaths` inline, operand order
  (`0.5f * v`, `TempRight *= -1.0f`, `CMaths::Max(0.0f, x)`, `DotProduct(FindPlayerSpeed(-1), Diff)`) and
  `Process_DW_HeliChaseCam`'s second `Reset()`.

## Learned

- **An inlined call's parameter location lists say which argument came first.** dwcmp `--inlined` showing
  `CMaths::Max@N: v1 original =1.0f / ours d8` (and `v2` the other way round) means the original wrote
  `CMaths::Max(1.0f, x)`; this held for 13 Min/Max calls, and for `DotProduct` (`v1` in `r0`: the call result came
  first). Swapping them changed no byte on either build.
- A function-scope static the DWARF lists without a location (`fnscope-noloc`) is a non-const static whose reads
  folded: declare it (`static float X = value;`) and read it where the literal was. When the reads are dead too
  (LookBehind's `gLookBackZModColMod*`), the values aren't in the binary; reading them into unused locals gives the
  DWARF back.
- A static declared in the original's `if` branch and folded into a `select` still puts the declaration's line
  (`femalePartsOffset`, 3181) after the condition's.

## Next

- `Camera.cpp`: see #1590's newest `Released.` comment (what dwcmp still flags, the 4 enums left, the line-by-line
  read).
