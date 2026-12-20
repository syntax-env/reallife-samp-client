# 2026-11-02: Types audit leftovers and MobileMenu's enum uses

**Done**

- Fixed the `types:` differences (`tools/dwcmp.py --types`) that #1310 and #1316 left in files that were in open
  PRs then: Pad (`bool` statics, `UInt32 Cunt`, `Int32 Key`), ControllerConfig (`UInt32 SetOrder`, with the `+ 1`
  at the declaration as in `SetControllerKeyAssociatedWithAction`), AEPoliceScannerAudioEntity (`Int16 i`),
  AEScriptAudioEntity, Events (`eMoveState`, `AnimationId`, `int8`, `const CVector` copies, `CTaskSimpleGoToPoint *`,
  `CTask *pTaskEnterCar`), MobileMenu (loop counters; `IsConflictedControl` as the DWARF has it: `inner`, a
  `bInWhitelist` loop over `whitelist` instead of `OSArray::Find`; `SelectScreen::Update`'s `highlighted`,
  `yCoord`, `ySize`), Shadows (`StoreShadowForPedObject` nested in two blocks with `CEntity *pPlayer`,
  `bIsPlayer`, `ShadowStrength`), boat (`FillBoatList` with the DWARF's names and `int16` counters), Vehicle
  (`RwObjectIdAssoc upgradeAssoc`), watercannon, the OS wrapper (`OS_FileSize`'s `int curPos`/`size`,
  `LIB_InputUpdate`), and three the audit's table didn't name: garages (`Int32 Garage`), script12 (`UInt16 loop`),
  zones (`loop`/`C`). Also `_rpMatFXSyncEnvMap1Data`'s `const RwV3d MapPos` with `CoordU`/`CoordV` (the
  nonmatching `CustomPipeRenderCB` keeps its one-instruction difference).
- MobileMenu's compile unit now lists the same enums as the original's: `eNormalSave`, `RS_MP3` and
  `AnimManager.h` (for `AssocGroupId`).
- `--types` lines over every compiled unit: 67 before, 27 after (24 are `CTaskComplexSeekEntity<T>::Clone`'s
  `CTask *p`, left as #1316 decided; 3 are OSWrapperInt's `allFaces` in the vendored NVIDIA file and
  `WarBilling_RequestPurchase`'s `bool ret`, both left). In the objects touched: `typedefs` 42 to 33, `consts`
  51 to 50. Code unchanged throughout.

**Learned**

- `FillBoatList`'s distances are assignments inside the conditions: the line table's columns put the `*`/`+` of
  `fBoatDistSqr` on the `if` line at the offsets an `if ((fBoatDistSqr = ...) < ...)` gives, and computing
  `fBoatCamDistSqr` as its own statement before the `if` changes the code (it's no longer sunk past the dot
  test).
- A CU's enum and class lists are evidence of the source's spelling and includes (`docs/symptoms/cu-type-lists.md`).

**Next**

- MobileMenu's CU still differs in full types: the original has `CPtrList`, `CPtrNode`, `TextureCategory`,
  `WidgetPosition` and not `CPreviousMessage` (ours includes `messages.h`, the original's file list doesn't).
- `RS_MP3` in `AudioScreen` and `RadioSelection::HandleInput` is **unconfirmed**: the CU only says some
  `eRadioStations` enumerator was used; `<= RS_MP3` could be `< RS_OFF` (which should give the same code; untested).
