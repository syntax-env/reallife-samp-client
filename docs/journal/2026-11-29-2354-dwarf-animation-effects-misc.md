# 2026-11-29: DWARF pass over twelve Animation, Effects, Renderer, Interiors and win units

**Done.** I fixed locals, scopes and inlined calls against the original's DWARF in `AnimBlendAssociation`,
`AnimBlendSequence`, `skidmarks`, `occlusion`, `2dEffect`, `CustomRoadsignMgr`, `InteriorOffice`, `Interior`,
`fxSystem`, `fxUtils`, `fxEmitter` and `osw`. The bytes are unchanged on both architectures.

**Learned.**
- `fxUtils`'s `OpenFile` and `CloseFile` return through a local that has no location: `void *id` and
  `int32 fileCloseResult`.
- `FxEmitterBP_c::Render`'s `fadeAreaStart`/`fadeAreaEnd` are function-scope locals with no location. That is the
  folded-static symptom (`docs/symptoms/a-function-scope-local-with-no-location-is-a-folded-static.md`), and writing
  them as `static float` fixes it.
- `Interior_c::AddPickups` declares `numPickups`, `count` and `maxPickups` at function scope. Moving their
  initialisers up with them changes the bytes; assigning them inside the `if` doesn't.
- `CRegisteredCorona::Update` has two identical `CMaths::Max` statements, which the compiler merges, and dwcmp
  reports one of them as an extra call. Writing that one as `MAX` changes the bytes, so it is left as it was.
