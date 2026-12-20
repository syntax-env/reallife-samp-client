# Code/Objects Object.cpp (wip)

## Done

- `Object.cpp` written in full (57 functions); 45 match, so it waits in `wip/Code/Objects/Object.cpp` with a list of
  what's left (#146).
- Headers it needed: `CEntity::GetIsStatic` corrected (below), `IsMIMagnet` in `ModelIndices.h`, `CRope` and more of
  `CRopes`, `CRadar::ClearBlipForEntity` with `eBlipType`, `CGarages::IsModelIndexADoor`, `CTrain::FindNearestTrain`,
  `CProjectileInfo::AddProjectile`, `CShadows::StoreShadowToBeRendered`, the shadow textures, and a new
  `Weapons/explosion.h` (`CExplosion::AddExplosion`, `eExplosionType`).

## Learned

- `CEntity::GetIsStatic()` tests `bIsStatic || bIsStaticWaitingForCollision` (its 49 inlined copies test the mask
  0x40004); the header had only `bIsStatic`. No decompiled unit used it before.
- The model-info flag at 0x100 that `CObject::ProcessControl` tests is `CClumpModelInfo::GetIsAnimated`.
- `CColModel::m_level` (0x28) is the collision store slot `CColStore::AddRef`/`RemoveRef` take, and
  `m_hasCollisionVolumes` is the bit `CObject::Init` tests before adding the reference.
- `CObject`'s destructor and the train crossing use `m_pRelatedDummy`'s position for the bridge lights.
- New symptoms: `inline-or-helper-teq`, `literal-vector-argument-keeps-constants`, `sum-operand-order-call-order`,
  `clamp-select-into-constant`.

## Next

- The rest of `Object.cpp` (the wip comment lists each function), then it can go to `src/`.
