# Code/ModelInfo from source (#117, part 1)

## Done

- `BaseModelInfo.cpp`, `AtomicModelInfo.cpp`, `ClumpModelInfo.cpp`, `LodAtomicModelInfo.cpp`, `ModelInfoAccel.cpp`,
  `PedModelInfo.cpp` and `WeaponModelInfo.cpp` build from source. `ModelInfo.cpp` and `VehicleModelInfo.cpp` are
  left for a second pull request on the same issue.
- Headers: `handy.h` (`Get2DEffectAtomic`, `GetFirstObject`, `GetAnimHierarchyFromFrame/Clump`, inline
  `GETANIMHIERARCHYFROMCLUMP`), `AnimManager.h` (`ms_aAnimBlocks`, inline `GetAnimationBlock(int32)`,
  `GetAnimationBlockIndex`, `GetAnimation` by hash key, `BlendAnimation` with a hierarchy), `RpAnimBlend.h`
  (`RpAnimBlendCreateAnimationForHierarchy`), `rpskin.h` (vertex bone weights, `RpSkinAtomicSetHAnimHierarchy`),
  `tag.h` (`CTagManager::SetupAtomic`).

## Learned

- `CAtomicModelInfo::SetupVehicleUpgradeFlags` loops over function-local static `{prefix, flag}` tables ending in a
  NULL prefix; the original unrolled those loops.
- `CModelInfoAccelerator`'s file name reset is `strcpy(m_FileName, "")`: with `m_FileName[0] = 0` the global's
  constructor folds into data and the unit loses its static initializer (`docs/symptoms/missing-static-initializer.md`).
- `GetFrameNodeName` is declared locally in each unit for now: `NodeNamePlugin.h` isn't written yet, and which header
  the original took it from isn't in the DWARF.
- `CPedModelInfo::m_pPedIds` names start with an `S` that `FindPedFrameFromNameCB` skips (it compares from the second
  character).

## Next

- `ModelInfo.cpp`: `Initialise` inlines `AddAtomicModel`, `CStore`'s `Init`/`ForAllItemsUsed` and
  `C2dEffect::Shutdown`, and the static initializer builds every store with the model infos' inline constructors
  (`AtomicModelInfo.h:61`, `:129`, `LodAtomicModelInfo.h:34`, `TimeModelInfo.h:24/46/60`, `ClumpModelInfo.h:53`,
  `WeaponModelInfo.h:14`, `PedModelInfo.h:70`).
- `VehicleModelInfo.cpp` (9.3 KB).
