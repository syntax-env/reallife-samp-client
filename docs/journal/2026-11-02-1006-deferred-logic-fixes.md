# 2026-11-02: deferred logic and type fixes (from the dwcmp --inlined/--types audits)

## Done

Applied the logic and type leads that #1303, #1307, #1309 and #1310 left for later because their files were in
open PRs (now merged). Each was checked against the original (`tools/locals.py`, `tools/lines.py`, `tools/anno.py`,
`tools/dwcmp.py --loclists/--inlined`, `--types` from #1308) before it was changed; `make` stays identical.

- Real constants: `ComputeFleePedResponse`'s `GetRandomNumberInRange(3000, 6000)` (unused result), `Process_AimWeapon`'s
  `CamDirection` sentinel -101 (both fail `> -100`), `Process_1rstPersonPedOnPC`'s `CloseDistCamToWall` 0.75f
  (unused), `FireOneInstantHitRound`'s `koBaseAnim = ANIM_STD_KO_FRONT` and `FireM16_1stPerson`'s `nHeliDamage = 4`
  (both unused; where the original used them isn't known), the TouchSense `st = -4` locals, `NVEventEGLInit`'s
  `EGLVersion = 2`.
- Same values, the original's spelling: `ChooseComponent` rule 3 (`GetRandomNumberInRange(-1, numComps)`, `== -1`),
  `CPlane`'s `CDoor::Init(3/2/4, nAxis, 16)` (train.cpp's form; `m_nDirn = nDirn | nExtraFlags`),
  `CPlane::VehicleDamage`'s component loop `i = 12..24`, `CBike::DamageKnockOffRider`'s `fScaledTop` (1.5/3.0) and
  `fScaledBottom` (0.05/0.0375; the names were swapped), `CCam::LookRight`'s `signForLeftRightSwitch` ±1 and
  `Offset = sign * HALFPI` (placement a guess), `MaxRotationDown` positive with `-MaxRotationDown` as the bound
  (`Process_Rocket`, `Process_FollowPedWithMouse`), `CWorld::ProcessVerticalLineSectorList_FillGlobeColPoints`'
  `Sign` (-1, set to 1 when the line goes up), `CEventEditableResponse`'s `iTaskTypeToAvoid1..3`/`iTaskTypeToSeek`.
- Types: `pTrailer` and `CIdleCam::SetTargetPlayer`'s `pPlayer` are `CEntity *`, `ComputeCopCarBeingStolenResponse`'s
  `pPlayerPed` `CPlayerPed *`, `NvFSize`'s `pos`/`size` `int`, the movie zip `offset`/`length` `unsigned int`,
  `LIB_InputUpdate`/`LIB_PointerSetDoubleClickDelay`'s `i` `unsigned int`, `_rwD3D8FindCorrectRasterFormat`'s
  `format` `RwUInt32`, `GetRQFormatForRaster`'s `RwRasterFormat`.

## Learned

- Not every `=const` difference is a value: a local set by `x = a; if (c) x = b;` keeps only one constant in its
  location list, and which one depends on the source's order. `Sign` (const 1 in the original, -1 in ours) matched
  the DWARF once written `Sign = -1; if (dz >= 0) Sign = 1;` (same select, same bytes). `CBike::PreRender`'s
  `fOutsideVector` (`=1 d0` against `d0 =-1`) is the same select; neither order reproduced the original's list,
  so it stays as it was: the "opposite sign" lead was not a sign difference.
- `CAEFrontendAudioEntity::AddAudioEvent`'s `SetAudioEvent` 47 against 49 is gone from `dwcmp --inlined` since #1301
  fixed the case order: it was a mispairing.
- `CTaskComplexSeekEntity<T>::Clone`'s `p` as `CTask *` (with casts at the setters) changed the code of 13 objects
  (Serialize and ControlSubTask copies): not applied. Neither was `WarBilling_RequestPurchase`'s `bool ret` (changes
  both its copies) nor `NVHHDDSLoad`'s `allFaces` (`thirdparty/nvidia-tegra`, needs a patch with `VENDOR.md`).

## Next

- Still open: `CCam::LookRight`'s `GroundDistance` (`=0 d12` against `=9 d12`), `CCamera::UpdateSoundDistances`'
  `Inter` (the original has a `TempVec` local and `Inter` holds no 5/0.5), the named constants of
  `Process_1stPerson`/`Process_1rstPersonPedOnPC` (`MaxHorizontalAngle`, `DistBack`, `HeightOffSet`, ...), the
  `CTaskComplexSeekEntity<T>::Clone` shape, and the rest of #1310's open-PR table (Pad, MobileMenu, Shadows, boat,
  watercannon, Vehicle's `upgradeAssoc`).
