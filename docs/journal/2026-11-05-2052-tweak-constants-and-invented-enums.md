# 2026-11-05: tweak constants for Physical.cpp and Bmx.cpp, invented enums made #defines

## Done

- `Physical.cpp` declares the 17 file-scope `TweakFloat`s that its compile unit lists, where the DWARF's decl_lines put them:
  `POOL_BALL_*` at the top, the less-bouncy speed limits and impulse multipliers before `ApplyCollisionAlt`,
  `DUMPTRUCK_DETATCH_*`/`FORKLIFT_DETACH_OBJECT_IMPULSE` before `PositionAttachedEntity`. It also gets
  `BILLS_EXTENSION_LIMIT` for the wheel ratios and `SOUND_POOL_HIT_CUSHION` from a new `Audio/PC/ScriptAudioEvents.h`,
  copied from the generated header. `Bmx.cpp` gets its 26 `BMX_*`/`MTB_*`/`MAX_*` tweaks the same way, plus
  `BILLS_EXTENSION_LIMIT`, which needs `#include "Automobile.h"`. Both units' constant lists now equal the original's
  (`tools/cuenums.py`).
- `CPhysical::ApplyFriction`'s `TWEAK_FRICTION_SPARK_MOVESPEED` and `_DIRECTION` now have the DWARF's values, 0.25f
  and 0.1f. The code multiplies by 12.5f and spreads over ±0.2f, so each tweak is folded with a constant factor (50
  and 2). The factors' spelling is ours and is commented as unconfirmed. The `TEST_BIKE_FRICTION_*` locals are plain
  `float`s, as the DWARF types them.
- The peds' frames (`PED_NULL`..`MAX_PED_NODES`) moved from their own enum in `Ped.h` into `HierarchyIds.h`'s frame enum,
  where the DWARF has them. This went in a separate PR.
- Anonymous enums that only our compile units have became `#define`s with the same names. None of their
  enumerators appears anywhere in the original's DWARF. The list is in the commit message. Class-scoped ones moved
  before their class.

## Learned

- A file-scope `static TweakFloat X = ...` (`const float`) folds like the literal: no byte changed in either build.
  Even `MagnitudeSqr() < 0.09f` written as `MAX * MAX` with 0.3f folds to the same constant.
- `fRotateChassisX - Abs(lean) * 0.05f` and `fRotateChassisX + Abs(lean) * BMX_LEAN_TO_PITCH_SCALE` (-0.05f) compile to
  the same bytes: InstCombine turns `x + y * -C` back into `x - y * C`. A negative tweak can therefore be written as
  the original wrote it.
- The DWARF doesn't record which literal uses a file-scope constant, only the constant itself. Where the same value
  means several things (`BILLS_EXTENSION_LIMIT`'s 1.0f, `BMX_CRANK_BUNNYHOPPOS` for leaning forward), the uses are
  picked by meaning. `Trailer.cpp`'s compile unit also lists `BILLS_EXTENSION_LIMIT`, but its 1.0f ratios are
  ambiguous, so they stay as they are.
- A `#define` can only remove DWARF and never adds any. A cuenums `--brief` sweep before and after a header change
  shows whether any unit lost a "same" entry.

## Next

- `Camera.cpp`'s 19 `TWOPLAYER_*` and other file-scope tweaks (open PRs #2203 and #2219 hold the file).
- `Streaming.h`'s `STREAMING_*` enum appears in 31 units but is ours. The original's is `STRINFO_*`
  (`STRINFO_NOTLOADED`...), so renaming it would turn those units' entries into matches.
- Named enums only in ours (`ePrincipalAxis`, `eCoverPointType`) type members and parameters, so they need a look at
  the DWARF types first. `door.h`'s `DOOR_*` enums and `ModelInfo.h`'s `MODELID_*`/`NUM_MODEL_INFOS` are in files
  that open PRs touch.
- `Physical.cpp` still lacks two libc++ `__numeric_type<float>`/`__promote_imp` constants that the original has, from
  a `<cmath>` overload (`std::pow` or similar) somewhere in the unit.
