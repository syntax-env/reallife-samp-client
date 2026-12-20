# 2026-11-06 02:34: closing pass for Renderer (3/16), Pipes (1/2), RW tool and plugin (1/3, 2/3)

## Done

- #1535 (mblur, 2dEffect, birds), #1531 (Code/Pipes 1/2), #1494 (RWMBR/SDK/tool) and #1484 (RWMBR/SDK/plugin 1/3)
  taken to done: cuenums clean or explained, every `dwcmp -a --types --inlined` local difference fixed or explained,
  the units read. #1485 (plugin 2/3): every dwcmp/cuenums item done; rpmatfx's and rpskin's remaining functions
  only scanned.
- Mostly DWARF-backed locals the earlier passes had folded away: plugin callbacks' `atomicData`/`ppData` slot
  pointers, `const` where the DWARF has it, `int` where it says `int` rather than `RwInt32`.
- Shared header: `Templates/Pool.h`'s `CPool::New` flag is the DWARF's `wrap` (name only).
- Original bugs noted: the env/atomic copy constructors in CustomCarEnvMapPipeline `memcpy` only `sizeInObject`
  (a pointer's) bytes; `RtDictRemoveEntry` stores the address of the slot past the end; bsplit's stream read frees
  the split data's address.

## Learned

- **A local's location list tells its initializer.** A local whose first value is a constant the code doesn't need
  (`pixelIndex` = 0, `fBDN` = 0, `RpHAnimFrameGetID`'s `result` = -1) had that initializer in the source; adding it
  changes no byte and clears dwcmp's `--loclists` row.
- **`const` with no location and no constant value** (CarFXRenderer's `drDepth`, rtcharse's `tilewidth`) means the
  original computed it from something the compiler later folded or dropped; a literal there puts a
  `DW_AT_const_value` the original doesn't have. Without the expression, leave the literal and say so.
- **A class's member declarations are in every unit's DWARF**: mblur's `FxType` enum came into the original's unit
  only through `CMBlur::AddRenderFx(..., FxType)`, a declaration with no code in this build. cuenums' "only in the
  original" can be a missing member declaration, not a missing literal.
- **An inlined callee's body spelled out** (effectPipesMBR's env-map branch) shows as `calls-extra` in dwcmp when ours
  calls the helper: the original wrote the statements, and its line table has them at the caller's lines.

## Next

- #1485: a line-by-line read of rpmatfx's and rpskin's remaining functions; x86matbl's `RwMatrixFlag`/`RwMatrixType`
  (only in the original's unit, no literal fits) and linear/param's extra `matrix` local stay explained.
