# 2026-10-21 22:00 — Code/Effects fxLoad (chunk #113, part 2)

## Done

- `src/Code/Effects/fxLoad.cpp` from source: 11 of 11 functions match, none taken from the original. It holds the
  effects loaders:
  - `FxManager_c::LoadFxProject` and `LoadFxSystemBP`;
  - `FxSystemBP_c::Load`;
  - `FxEmitterBP_c::Load` and `LoadTextures`;
  - `FxPrimBP_c::Load`;
  - `FxInfoManager_c::Load`;
  - the four `FxInterpInfo*_c::Load`.
  Chunk #113 is complete.
- One FAKEMATCH: `LoadFxProject`'s first extension store is written as pointer arithmetic (cleanup issue #372).
- Header changes:
  - `fxEmitter.h`: `FxEmitterBP_c`.
  - `fxSystem.h`: `FxName32_t` is `struct { char txt[32]; }`.

## Learned

- `FxName32_t` is declared, not defined, in most compile units; only one has the complete struct (`char txt[32]`). The
  generated `fxSystem.h` took a declaration and printed an empty struct. `tools/dwarf2h.py` should prefer a complete
  definition over a declaration (unconfirmed which units have it; `llvm-dwarfdump --name=FxName32_t` lists all three).
- Each `FxInfoManager_c::Load` branch calls `AddFxInfo`, `Load` and a `ReadLine`, and clang tail-merges them into one
  block. Only the emission infos skip the time-mode line, and that line is read only when `version > 0`.
- `FxSystemBP_c::Load` returns false on every path (the original's `moveq r0, #0`).
- New symptom: `docs/symptoms/separate-ifs-keep-load.md`.

## Next

- Other open chunks.
- `tools/dwarf2h.py`: prefer complete struct definitions over declarations.
