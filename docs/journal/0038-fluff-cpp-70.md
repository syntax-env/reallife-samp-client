# 2026-10-19: fluff.cpp (#70)

**Done**

- `Code/Renderer/fluff.cpp` builds from source (30 functions: plane trails, escalators, the empty plane banners and
  moving things); the library is identical with 76 units from source.
- Header bodies from the DWARF's inlined copies: `CPool::GetNoOfFreeSpaces` is `m_nSize - GetNoOfUsedSpaces()`,
  `CEntity::UpdateRwMatrix` takes `GetRwMatrix()` into a `pRwMatrix` local first, `CTimeCycle::GetSkyBottom*` are
  inline. New partial headers: `Renderer/fluff.h` (with `CEscalator`'s inline constructor/destructor), `Sprite.h`
  (`TempVertexBuffer`), `RWMBR/SDK/src/pipe/p2/baim3d.h` (Im3D, with RenderWare's vertex macros and the `tempRGBA`/
  `tempV3d` temporaries the DWARF records).

**Learned**

- Four more symptom rows (a 2-byte tail call to the next function, `MIN`/`MAX` double evaluation, shrink-wrapping
  and local declarations, header bodies from inlined locals).
- Reading branch targets wrong cost an hour on `CPlaneTrail::RegisterPoint`: its zero-time path joins the shift
  path's tail (the time is set when the slot was empty too, as in gta-reversed). Check where each branch lands
  before searching for scheduling causes.

**Next**

- More unit chunks: `RWMBR/SDK/world` (2/5) (#28), `Control (10/27)` (#92), `Pipes (2/2)` (#64).
