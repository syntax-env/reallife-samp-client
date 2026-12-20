# PC forms, wave 24: RenderWare camera, vector and matrix (#2584, #2585, #2586, #2590)

## Done

Every item tried in Android's source and decided on Android's binary: `make` and `make ARCH=arm64` identical,
`dwcmp -a --types --inlined --scopes --loclists`, `cuenums.py` and `lines.py --cols` (each row's column against
the original's) before and after.

- **#2584 `CameraBuildPerspClipPlanes`** (inlined in `CameraSync`): adopted the original's locals (`vRight, vUp, vTmp,
  vCOP, vTmp2` on one line, then `cameraLTM`, `recip`, `scale`, `i`, `frustumVerts`, `frustumPlanes`, as its lines
  238-245 have them), `scale = -camera->viewOffset.x` and the corners and planes through `frustumVerts` and
  `frustumPlanes`. `dwcmp` loses four of its five missing inlined locals (`scale`, `frustumVerts`, `frustumPlanes`,
  `target`; the parallel planes' `frustumPlanes` is left, not this issue's) and the corner copies' rows get the
  original's columns (`frustumVerts[0] = vTmp` at :21). PC's `RwV3d *target = &frustumVerts[i + 4];` at the top of the
  loop keeps armv7 identical but changes arm64's loop (LSR picks a counter from 0 to 0x24 against the original's
  negative counter to zero, 9 instructions); `RwV3d *target;` declared there and assigned after the near corner's
  three statements matches both. The original has no rows on 277-280 or 284-286 to say where the assignment is.
- **#2585 `CameraUpdateZShiftScale`**: adopted the `switch` with a `rwPARALLEL` case and a `default`, each in braces,
  and `((RwReal)1) / (camera->farPlane)`. The switch's rows now have the original's columns (load at :21, compare
  at :5); the divisions' rows are the original's minus 8, the indent clang-format gives case bodies. The enum stays
  in the unit's DWARF (`cuenums.py` 6/6).
- **#2586 `bavector.cpp`'s `VectorMult*`**: adopted `imageX = ((scale) * (matrix->right.x));`,
  `imageX = ((imageX) + ((scale) * (matrix->up.x)));`, `pointOut->x = ((imageX) + (matrix->pos.x));` and, in the
  two Vector ones, `pointOut->x = (((scale) * (matrix->at.x)) + (imageX));`. The rows that differ now are only
  clang-format's: it drops the original's space in `( (scale)`, so the multiplies are a column early.
- **#2590 `RwMatrixRotateOneMinusCosineSine`**: adopted the bracketed lines and `vCrossed` first in up.z and at.x.
  Also bracketed `((RwReal)1) - vLeading.x` and the two like it as `(((RwReal)1) - (vLeading.x))`: the original's
  `vsub` rows are at 36 and 33, one column past the unbracketed text. Every statement's row now has the original's
  column on both builds (the switch's case bodies and the return differ by indent only).

## Learned

- The SDK header we have (`plcore/batypes.h`) has no macros for these bracketed sums and products, so they are
  written out; the RW source's macro-expanded text is what the columns show.
- A pointer local initialised at the top of a loop body (`RwV3d *target = &v[i + 4];`) can change arm64's
  loop-strength reduction against the same address computed where it's used, with armv7 unchanged.

## Decided

- Kept clang-format's layout where it moves columns (case bodies, `( (`, the `distance =` lines that now fit on one
  line): the build's DWARF comes from the original.

## Next

- `CameraBuildParallelClipPlanes`' missing `frustumPlanes` local (`dwcmp` on `CameraSync`).
