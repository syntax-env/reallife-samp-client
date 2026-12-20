# 2026-10-20: Code/Objects (#145), BreakObject, DummyObject and HandObject

**Done**

- `Code/Objects/BreakObject.cpp` (33 functions: the breakable geometry plugin, `BreakObject_c`, `BreakManager_c`),
  `DummyObject.cpp` and `HandObject.cpp` (8) build from source; the library is identical with 102 units from source.
  Decompiled from the code and the DWARF only.
- Headers:
  - New hand-written: `Objects/BreakObject.h` (the plugin structs and both classes), `Objects/HandObject.h`.
  - New partial: `Objects/ObjectData.h` (`CObjectInfo`), `Effects/fx.h` (`Fx_c`), `fxSystem.h` (`FxSystem_c`, full
    layout), `fxUtils.h` (`FxPrtMult_c`), `fxEmitter.h` (`RenderBegin`/`RenderAddTri`/`RenderEnd`), `RwStuff/lights.h`.
  - Additions: `CDummyObject::CreateObject`/`UpdateFromObject`, `CMirrors::TypeOfMirror`,
    `CPostEffects::IsVisionFXActive`, `GetFirstAtomic`, `RpAnimBlendClumpInit`, RenderWare's `RwObjectGetType`,
    `RpAtomicGetGeometry`, `RpGeometryGetMaterial`, `rwstrlwr` and the hierarchy push/pop flags.
  - `HAND_OBJECT` (5) for `ObjectCreatedBy` is a guess at the name (**unconfirmed**; not in the DWARF).

**Learned**

- Four symptom rows (`docs/decompiling.md`): a signed `new[]` count's overflow check, stores through a local but
  reads through `*pp`, a struct copy that went through the stack, and an early return before a loop.
- `BreakableStreamRead`'s `new char[(uint32)allocSize]` cast is **unconfirmed**: the DWARF has `allocSize` as
  `int32`, and only the cast drops clang's check.

**Next**

- The next unclaimed chunks, smallest first (#142 Interiors, #77 Renderer).
