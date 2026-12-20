# 2026-10-20: Code/Vehicles (7/11) (#190), QuadBike and Trailer

**Done**

- `Code/Vehicles/QuadBike.cpp` (12 functions) and `Trailer.cpp` (14) build from source. The library is identical
  with 112 units from source.
- Headers:
  - New `Vehicles/QuadBike.h` and `Trailer.h`, from the reference.
  - The reference's `FrontEnd/HID.h` (with `OSGamepad.h` and `LIBArray.h`) and `Control/record.h`.
  - Inline `CPad::GetAmountMouseMoved`, `mod_HandlingManager` and `CCollision::ProcessColModels`.
  - `RpGeometryGetNumMorphTargets`/`GetNumTexCoordSets` and `RwFrameGetParent`.
  - `CVehicleModelInfo::m_wheelScale` is now public, as the DWARF says.

**Learned**

- Eight symptom rows (`docs/decompiling.md`), among them:
  - wrong call targets that funcdiff can't see (llvm-objdump's PLT labels are one entry off);
  - section creation order and `$d` symbols;
  - the double-evaluating `MIN`/`MAX` macros;
  - reciprocal multiplies;
  - a constant one ULP off, which is a folded expression.
- `ProcessControl`'s damping needed the variables' roles worked out from which values the compiler keeps in core
  registers (`ldr`, `movw`/`movt`) and which in VFP registers. The roles only came out once the code was written with
  `TurnResistance.x` as the per-case value.

**Next**

- The next unclaimed chunks; `_rxOpenGLInstance` (#31) and `Shop_FurnishAisles` (#142).
