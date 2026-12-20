# 2026-11-03: fx.cpp's bullet effects named from the DWARF (#392)

Session: ai_2.

**Done**

- `src/Code/Core/SurfaceTable.h`: the surfaces' bullet effects, the DWARF's anonymous enum from the original's
  `SurfaceTable.h:259`: `BULLETFX_NONE`, `_SPARKS`, `_SAND`, `_WOOD`, `_DUST` (0-4).
- `Fx_c::AddBulletImpact` (`Effects/fx.cpp`) uses them for its `GetBulletFx` test and switch. `make` stays identical.

**Learned**

- What's left in `fx.cpp` has no DWARF name: the random masks (`m_randomizer & 7`), the frame-counter masks, the
  debris system's prim slots (`EnablePrim(2, ...)`) and the player indices of `FindPlayerPed(0/1)`.

**Next**

- Nothing left in #392 that the DWARF names.
