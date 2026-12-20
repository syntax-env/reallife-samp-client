# 2026-11-06 02:43: naming close-outs (#297, #343, #328, #340, #300) and train.cpp's intent (#1659)

## Done

- PR #2252 (#297, #343, #328), #2261 (#340, #300) and the train.cpp PR (#1659): every unit of those issues
  compared with its compile unit (`tools/cuenums.py`), what's left explained in the PR bodies.

## Learned

- **A CU lists its file-scope constants in the order of their first use**, not their declaration order (QuadBike's
  `QUAD_SPEED_DAMP_X`, `_Y`, `QUAD_RESISTANCE_INAIR_X`, `QUAD_SPEED_DAMPEXTRA_Y`, declared on lines 104-108 with
  RESISTANCE first). That order places a constant among literals of the same value: `QUAD_INAIR_ROTF` comes before
  the mouse multiplier, so the lean force's `0.0015f` (earlier in ProcessAI) is it too. **Unconfirmed** as a rule
  beyond QuadBike: check it on a unit whose constants are all placed (`llvm-dwarfdump --debug-info` of the CU,
  the `DW_TAG_variable`s with `DW_AT_const_value` in DIE order, against the source).
- **A local's location list says whether it is reassigned**: QuadBike's `fSpeedMultY` is the constant 1.0f
  throughout in the original (`dwcmp --loclists`), so it was initialised from `QUAD_SPEED_DAMP_Y` and the damping
  went into `TurnResistance`; the line's columns then spell the compound assignment (`*=` at the column after the
  left-hand side). Same bytes either way.
- **A function-local enum** (`CIplStore::LoadIpl::IPLLoadingStatus`) shows in cuenums' `differ` as declared in
  another scope: declare it inside each function that the DWARF names.

## Next

- train.cpp's remaining dwcmp items are TaskSeekEntity.h's template members (`Clone`'s `operator=`, `Serialize`,
  `ControlSubTask`'s `CTaskTimer::IsSet`), shared by every unit that instantiates them: a Task-area change.
