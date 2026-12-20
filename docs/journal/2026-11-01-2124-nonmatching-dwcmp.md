# 2026-11-01: nonmatching.csv sweep from dwcmp's DWARF hints

## Done

Ran `tools/dwcmp.py --loclists --frame -v` over every `config/nonmatching.csv` entry (82, leaving out glass.cpp,
Entity.cpp, sprite2d.cpp, ClothesBuilder.cpp, TaskPartner.cpp, tag.cpp, clouds.cpp and zones.cpp for #1138/#1147)
and worked them from the most concrete evidence down. Five match and left the CSV (`make` identical):

- `CPopulation::AddToPopulation`: the gang-size and radius tests (lines 1407 and 1431, both `&&` at column 35, a
  tab less than the else arm's statements) come after the cop/civilian if/else, not at the end of its else arm; the
  radii are added on copies (`float fMinR = fMinRad;` ... `fMinR += 30.0f;`, columns 9/9/14/14 are those names'
  `+=`), so the closer radii's parameters keep no location after the adds as in the DWARF. That fixed the two
  `mov #-1` phi copies. Also the inlined helpers' local names (`IsSkateable`'s `pColEntity`, `PlaceGangMembers`'s
  `groupPlacer`, `IsSunbather`'s `pModelInfo`).
- `CPed::KillPedWithCar`: `fPedSidePos`/`fPedRelativeHeight` are initialised with their DotProducts on their
  declaration lines (dwcmp's "DotProduct moved to line 420/421"), and the knock-up test reuses the height; that fixed
  both the register swaps and the tail merge of `nHitType`. DWARF-only fixes on the way: `nHitType` starts as
  `WEAPONTYPE_RAMMEDBYCAR` and `nUDLR` as 0 (each arm sets nUDLR first), `fAnimBlendSpeed = 8.0f`/`fAnimPlaySpeed =
  1.0f` on their declarations with `+ 4.0f` in the arms, `bAffectsPed` set in the branch, `MIN`/`ABS` macros where
  dwcmp found no `CMaths` call, and `static float fScale...` (type `float`, no location, listed first).
- `CScripted2dEffects::GetIndex`: `int index = -1; int i; for (...) { const C2dEffect *p = &ms_effects[i]; if (p ==
  pEffect) { index = i; break; } } return index;` (index is const -1 in the DWARF: the found arm's assignment folds
  into the exits' select). The inlined copy in `GetEffectPairs` still matches.
- `CDarkel::DealWithWeaponChangeAtEndOfFrenzy`: `GetWeaponType()` at 946/958 (dwcmp's missing calls) and the chosen
  slot as `if (type == WEAPONTYPE_UNARMED) { = 0; SetCurrentWeapon(...); } else { = 4; SetCurrentWeapon(...); }`
  (the call's rows follow the 950/955 stores; 0 is on 950).
- `CCover::FindAndReserveCoverPoint`: the two target distances are computed before `if (!bForAttack)` (lines
  890-891 have no rows; the non-attack arm, 895, precedes the attack arm, 903), `PedToTarget` first as in the DWARF's
  order; `ABS` at 884.

DWARF-backed changes that don't match yet (dwcmp clean for them): `CShadows::StoreShadowForVehicle`'s `float scale =
1.0f; scale += ...` (821's `+=` at column 12, the lean load at 47), `CPad::GetHandBrake`'s inlined
`GetSpeed(0.0f, 0.0f, 0.0f)` and `fVehicleSpeed = (ABS(fVehicleSpeed) < 0.42) ? 0.0f : fVehicleSpeed;` (one location
only, the select at 2802:19), `CGarage::TidyUpGarageClose`'s `State` (no inlined `GetState`), `CTouchInterface::Clear`'s
`ABS` swipe tests.

## Tried, no match

- `CShadows::StoreShadowForVehicle`: `bIsPlayerVehicle` is const 0 in the DWARF but its value (r6) is passed on, so its
  true assignments were speculated away; `if (RC || FindPlayerVehicle() == pVehicle) b = true;` is worse (0.982).
  Line 949's call column (35) is right of its compare (33): `pVehicle == FindPlayerVehicle(...)` in some form.
- `CAEAudioEnvironment::GetDopplerRelativeFrequency`: the DWARF has `MIN`/`MAX` macros at the clamps, but with them
  SimplifyCFG speculates both arms (0.75); the arms span lines 84-94, so they hold more than the clamp.
- `CGarage::TidyUpGarageClose`: `== true` on `IsEntityTouching3D` with `State` still gives `cmp #0`.
- `CTouchInterface::Clear`: the original's first loop is one condition on line 1108 (columns 30 to 119) after the
  coordinates are read (1086-1090), not the `invalidDelta` flag; the delta has no `CVector2D::operator=` and its
  `operator-` no constructor (dwcmp). A rewrite, not tried.
- `CPopCycle::PickPedMIToStreamInForCurrentZone`: line 851's modulo has no inlined `GetNumPedsInGroup`, `Tries++` is
  a statement at 869 (column 9), the loop test at 848 columns 3 and 20; `bHappy` has four constant entries. Not tried.

## Learned

New symptoms: `docs/symptoms/test-after-the-join-shares-the-arms-indentation.md`,
`value-on-its-declaration-line-sunk-into-one-arm.md`, `constant-local-whose-assignment-folded-into-a-select.md`,
`select-of-two-constants-kept-by-a-call-in-both-arms.md`. dwcmp's `calls-moved` lines are worth reading: a
"moved" inlined call on a declaration line meant the value was computed there.

## Next: the remaining entries ranked by their DWARF hints

Most concrete first (dwcmp `--loclists --frame` output, `missing`/`extra` are locals):

1. `CVisibilityPlugins::RenderObjNormalAtomic`: missing `pAtomMatrix, result, len, dotProduct`, extra `pMatrix,
   camToObj, dist, dot` (rename and reshape to the DWARF's locals).
2. `CCover::DoLineCheckWithinObject`: missing `Point, Cross1-3, W, Side1-3, pTriangle`, extra `Dist1, Dist2, Ratio,
   Intersection, Dot3`; calls: two `operator*` missing, two `CMaths::Abs` extra (ABS).
3. `_rwRGBAFromImage8`: missing `palette, useSize, cur, colIn`, extra `col`. `RwResourcesAllocateResEntry`: missing
   `exhaustedOptions, end`, extra `list`. `BuildPixelSource`: missing `doAlphaDisacrd`.
4. `CPointLights::RenderFogEffect`: 21 missing locals, 13 extra: the draft's locals aren't the original's.
5. `CPopCycle::PickPedMIToStreamInForCurrentZone`: see above (line 848/869 shape, `bHappy` constants).
6. `CTouchInterface::Clear`: see above (line 1108's single condition).
7. `CPlayerPed::ProcessControl`: one `GetPlayerData` missing, two extra; `targetHealth` locations.
8. `CTaskSimplePlayerOnFoot::ProcessPlayerWeapon`: inlined accessors missing (`GetWeaponLockOnTarget` x19,
   `GetTaskSecondaryAttack` x17 where ours has `GetTaskSecondary`, `GetWeaponState`, `GetWeaponType` x4,
   `GetWeaponFireType` x4).
9. `CFireManager::Update` (a `CVector` constructor missing, `TotalWeight`), `CWeather::AddRain` (an extra `CVector`
   constructor, `Splash_Num`, `RoughPos`), `RQ_Command_rqSelectShader` (one `RQ_PopFromQueue` too many),
   `CPedAttractorManager::RegisterPed` (`SArray::Add` missing, `CPool::New`'s `wrap`), `CEventHandler::
   ComputeEventResponseTask` (`iSpotTime` of an inlined helper), `RxLockedPipeUnlock` (`node` of an inlined helper),
   `KeyboardControlsScreen` (`GetTexture`'s `ret`), `CSprite::RenderBufferedOneXLUSprite` (`GetZVal`'s `ZVal1/2`),
   `CEventDamage::ProcessDamage` (`iBodyPartToRemove`), `RtTileRender` (`_tkImageTileSetUpGlobals`'s locals).
10. Frame or slot hints only: `CMonsterTruck::ProcessEntityCollision` (frame shift +4, `nNoOfCollisions`),
    `CWidgetMissionTimers::Draw` (+8), `CVehicleModelInfo::PreprocessHierarchy`, `CBike::SetupSuspensionLines`,
    `ProcessCommands2300To2399`, `_rwPalQuantMatchImage`, `FxEmitterBP_c::Render`/`RenderHeatHaze`
    (`axisVertexIndices` missing), `CPlane::PreRender` and `CAEGlobalWeaponAudioEntity::ServiceAmbientGunFire`
    (constants with locations on one side), `_rwResHeapRealloc`, `RpGeometryAddMorphTargets`,
    `CPedGeometryAnalyser::GetIsLineOfSightClear`, `CBirds::Update` (`CamPos` missing), `CText::LoadMissionPackText`,
    `CAnimManager::BlendAnimation` (`blendOut`), `CTaskSimpleRunNamedAnim::ProcessPed` (`vec`, `pAnim2`),
    `cHandlingDataMgr::ConvertDataToGameUnits`, `CFormation::GenerateGatherDestinations_AroundCar`.
11. Order or calls-moved only: `CPathFind::DoPathSearch`, `RpGeometrySortByMaterial`,
    `_rwOpenGLNativeTextureReadD3D8`, `CAEFrontendAudioEntity::AddAudioEvent`, `CAEScriptAudioEntity::
    ProcessMissionAudioEvent`, `CGarage::TidyUpGarageClose`, `CAEAudioEnvironment::GetDopplerRelativeFrequency`,
    `CPad::GetHandBrake`, `CShadows::StoreShadowForVehicle` (see above).
12. dwcmp clean (no DWARF hint): `_rwES2fgets`, `updateUsage`, `CompareRequest`, `RpGeometryCreate`,
    `BuildVertexSource`, `RpClumpStreamRead`, `_rwOpenGLGetRasterFormat`, `_rwPluginRegistryGetSize`,
    `_rwPluginRegistryWriteDataChunks`, `MatFXMaterialStreamRead`, `CStreaming::ProcessLoadingChannel`,
    `FxSystem_c::Update`, `CHoldEffect::SetVertices`, `CCreepingFire::TryToStartFireAtCoors`,
    `FxEmitterBP_c::UpdateParticle`, `CTaskComplexLeaveCar::CreateSubTask`, `CAnimBlendAssociation::UpdateBlend`,
    `CControllerConfigManager::AffectPadFromKeyBoard`, `CTaskComplexWanderStandard::LookForChatPartners`,
    `CPedDamageResponseCalculator::ComputeDamageResponse`, `CTaskComplexEnterCarAsPassengerWait::
    CreateFirstSubTask`, `CBoat::BlowUpCar`, `CPlane::ProcessFlyingCarStuff`, `CWorld::ProcessLineOfSight`,
    `CGarage::FindDoorsWithGarage`, `CRemote::TakeRemoteControlOfCar`/`GivePlayerRemoteControlledCar`,
    `CPickups::CreatePickupCoorsCloseToCoors`.
