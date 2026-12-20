# 2026-10-20: Code/RwStuff ClumpLoad, handy and lights (#150, 10 of 10)

**Done**

- `ClumpLoad` (6 functions), `handy` (46) and `lights` (25) build from source, with every function matching. #150
  is complete, and 133 units now build from source.
- `tools/split.py` writes small constant-pool sections of pieces as mergeable `.rodata.cst16`
  (`docs/source-layout.md`). The plain relink stays identical.
- Headers:
  - The skin plugin's C functions in `rpskin.h`.
  - `handy.h`'s `GETATOMICFROMCLUMP`/`GETSKINFROMATOMIC`/`GETANIMHIERARCHYFROMATOMIC`/
    `GETANIMHIERARCHYFROMSKINCLUMP` as inline functions.
  - `CTimeCycle`'s directional and sky-top getters inline.
  - `RpLightSetFlags`, `RpClumpSetFrame`, `rwObjectSetFlags`/`rwObjectSetParent` and `RpWorldRemoveLight`.
  - `CWeather::LightningFlash` and `CPostEffects::m_fInfraredVisionHeatObjectCol`.

**Learned**

- With `lights.cpp` built, `.rodata` grew by 16 bytes. Its two `RwRGBAReal` initializers sit in a `.rodata.cst16`.
  In the original, ld had merged one of them into `WidgetListShop.o`'s identical constant, but the pieces' plain
  `.rodata` couldn't merge. The fix is the same as for string literals.
- `size != RwStreamRead(...)` and `RwStreamRead(...) != size` differ. The first loads `size` before the call;
  the second reloads it after, since `&size` escaped.
- `if (!(list[i] = Read()))` tests the returned value. Assigning first and then testing `list[i]` reloads the
  element and the array pointer, because the store could alias them without strict aliasing.
- A final struct copy written as separate member copies (`radius`, then `center`) can explain a register
  difference that a single assignment (one `vld1`/`vst1` pair) doesn't.

**Next**

- `weather.cpp` (#80), or the next chunk.
