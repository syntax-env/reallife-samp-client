# Code/Objects ObjectData, Projectile and CutsceneObject from source

## Done

- `ObjectData.cpp` (`CObjectData::SetObjectData`), `Projectile.cpp` (`CProjectile`) and `CutsceneObject.cpp` build from
  source (#146).
- Headers: `CObjectData` in `ObjectData.h`, a new `Projectile.h`, the full `CCutsceneObject`, the inline
  `CColTriangle::CalculateLighting` (its locals' types and lines from the DWARF), an inline
  `CAnimBlendClumpData::SetExtract3dVelocity`, and `CShadows::StoreShadowForPedObject`.

## Learned

- DWARF bit offsets count from the top of the storage unit: `CEntity`'s `bTunnelTransition` (`DW_AT_bit_offset` 0) is
  bit 31 of the first flag word, the flag `CProjectile`'s constructor sets.
- `SetObjectData` keeps the object-info index in a local: the original re-indexes `ms_aObjectInfo[index]` for the
  switch and looks the model info up again for the hanging case.
- `CProjectile`'s buoyancy constant (0x3a51b718) is one bit above `0.0008f`, so the source computed it (written as
  `0.8f / 1000.0f`; several products and quotients give the same bits).
- `ObjectCreatedBy` 4 is written by `CCutsceneObject`'s constructor (`CUTSCENE_OBJECT`, name unconfirmed); `CProjectile`
  writes 5, the same as `CHandObject`.
- New symptom: `divide-by-clamped-value-reciprocal-select`.

## Next

- `ProcObjects.cpp` and `Object.cpp`, the rest of #146.
