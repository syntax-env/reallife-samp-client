# 2026-10-30: Entity and EntryInfoList from source, chunk #125 done

**Done**
- `Code/Core/EntryInfoList.cpp` (3/3) and `Code/Core/Entity.cpp` (59/60 emitted functions) build from `src/`;
  `make` stays identical. Both were not started; this closes chunk #125 (Code/Core 4/18).
- `CEntity::CalculateBBProjection` is the one function that doesn't match: same size, one `vmul` with its operands
  commuted (`OffsetLength * MainVec.x` where the original has `MainVec.x * OffsetLength`; y and z match). It's in
  `config/nonmatching.csv`; about 15 rewrites of the tail didn't move it (Reassociate ranks).
- One FAKEMATCH, #718: `PreRender`'s inner switch on the grenade/molotov model indices is written
  `switch ((uint16)m_nModelIndex)` to get the original's `ldrh` (then `sxth` for the beach ball test).
- Header changes (all checked: header checks 542/549 as before, `Entity.h`'s vtable matches):
  - `CSimpleTransform()` zeroes its translation and heading (`Placeable.h`). Its only inlined copy
    (`GetIsBoundingBoxOnScreen`) clears all 16 bytes and inlines `CVector(x, y, z)`.
  - `Placeable.h` declares both `TransformVectors` (defined in `Placeable.cpp`; where the original declared them is
    **unconfirmed**). `RpAnimBlend.h` declares `RpAnimBlendClumpUpdateAnimations` (**unconfirmed** too).
  - `CCamera` befriends `CEntity` (`GetIsBoundingBoxOnScreen` and `PreRender` read the frustum and camera matrix).
  - `CUTSCENE_OBJECT` (4, `Object.h`) and `ENTITY_TYPE_NOTINPOOLS` (6, `Entity.h`): values from the code, names
    **unconfirmed**.
- `PreRender` and `CalculateBBProjection` were drafted by two forked helper agents in parallel, on scratch copies.

**Learned**
- New symptoms: a float's sign bit as an index (`bbExtents[*(uint32 *)&normal.x >> 31]`), a single ternary return
  for `GetColModel`'s `cmp #0; blt`, a `continue` inside a switch case (`Add(const CRect &)`/`Remove`), and a switch
  whose `true` case `break`s to a final `return true` (`IsEntityPointerValid`). All in `docs/symptoms/`.
- `DestroyEffects`' literal pool only matched with its cases in line-table order (ped queue before particle), as
  §4.1 says.
- `ModifyMatrixForTreeInWind` bends the matrix's `at` vector (`frame + 0x30` is `modelling.at`, not `pos`): read
  `GetRwMatrix`'s offset from the frame, not the matrix.
- `RpMaterialUVAnim*` and `RpMatFXAtomicQueryEffects` are declared locally in `Entity.cpp`: the RenderWare plugin
  headers (`rpuvanim.h`, `rpmatfx.h`) aren't hand-written yet.

**Next**
- #718 (the `uint16` switch) and `CalculateBBProjection`'s commuted multiply.
