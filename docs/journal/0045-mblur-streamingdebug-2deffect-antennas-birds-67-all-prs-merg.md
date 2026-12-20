# 2026-10-20: mblur, streamingdebug, 2dEffect, antennas, birds (#67); all PRs merged

**Done**

- The user asked for PRs to be merged by the agent. The 24 open PRs (#210 to #241) are merged into `main`,
  bottom-up with merge commits. Two needed `main` merged into their branch first:
  - #218: one playbook row.
  - #213, the audio headers: it branched off #212 and was never in the stack. `main`'s copies of its headers were
    supersets.
  `docs/workflow.md` and the `decompile-unit` skill now say to merge.
- `Code/Renderer` (3/16):
  - `mblur.cpp`: 14 functions.
  - `streamingdebug.cpp` and `antennas.cpp`: no code.
  - `2dEffect.cpp`: 33 of 34 functions. `CScripted2dEffects::GetIndex` is in `config/nonmatching.csv`; its
    inlined copy matches. The stream reader's case order is a FAKEMATCH (cleanup #242).
  - `birds.cpp`: 6 of 7 functions. `CBirds::Update` is in `nonmatching.csv`: same size, one commuted `vmul`.
  The library is identical with 95 units from source.
- New partial headers: `Renderer/birds.h`, `Renderer/clouds.h`, `Renderer/mblur.h`. Also a much fuller `2DEffect.h`
  (the attribute structs, `CEffectUserList`, `CScripted2dEffects`) and declarations in `Sprite.h`, `specialfx.h`,
  `weather.h`, `WaterLevel.h`, `Collision.h`, `TxdStore.h`, `handy.h`, `batextur.h` (`RwTextureGetRaster`) and
  `baim3d.h` (`RwIm3DVertexSetU`/`V`).

**Learned**

- Three symptom rows: bytes packed in declaration order, `static const` local arrays as `_ZZ` symbols in the literal
  pool, and a member re-read instead of cached.
- The DWARF lists variables declared on one line in reverse order: `VertR, VertG, VertB` means
  `UInt8 VertB, VertG, VertR;`.
- **Corrected:** #216 made `CWorld::GetIsLineOfSightClear` return `Bool8` to reproduce a compare with 1 in
  `CEventGunShot::AffectsPed` (wip). `CBirds::CreateNumberOfBirds` only matches with `bool`, so it's `bool` again,
  and that compare is unexplained.
- In the original, `operator*(const CVector &, float)` inlines `operator*(float, const CVector &)` (the DWARF nests
  them), but writing it that way breaks `CreateNumberOfBirds`. **Unconfirmed** how the original wrote them.
- gta-reversed's `Birds.cpp` had the constants guessing would have missed: the index list, `6.28f`, a `/ 6` phase
  offset, and a fade from `0.7` of the range.

**Next**

- The next unclaimed chunks, from `main`, merging each PR when `make` is identical.
