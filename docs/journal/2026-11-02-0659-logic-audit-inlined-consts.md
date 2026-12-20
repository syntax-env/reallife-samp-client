# 2026-11-02: Logic audit: wrong constants in matching code, from the DWARF's inlined-call and local values

**Done:** ran `tools/dwcmp.py --inlined --loclists` (PR #1295's version) over all 631 objects `make` builds from
`src/`, kept the location-list differences where both sides hold constants and the values differ (`const=X` against
`const=Y`, `=N` entries, floats' bits included), and triaged the 148 inlined-call and ~330 own-local hits. Fixed in
the source, `make` identical, `--check-src` clean:

- `CAEVehicleAudioEntity`'s `PlaySkidSound`/`PlayReverseSound`/`PlayTrainBrakeSound(-1, ...)` stop calls pass
  `1.0f, -100.0f` (the draft had `0.0f, 0.0f`; the body ignores them for -1); in `ProcessPlayerTrainBrakes` the
  quiet branch passes `fFrequency` (d1 in the original). `CAEWaterCannonAudioEntity::Terminate` passes -1, -1 and
  -100 dB (draft 0, 0, 1.0f).
- `CPedModelInfo::CanPedDriveCars` takes a bit index (`ChooseCivilianOccupation` passes 12, the draft had the mask
  0x1000; `ChooseCivilianOccupationForVehicle` passes `VehicleList`, not `1 << VehicleList`), as `GetFlag` (#1300).
- Arguments whose code folded away: `CWeapon::AddGunshell`'s unused `rot_spd` is `GetRandomNumberInRange(-20, 20)`
  (draft ±10); `CCarAI::TellOccupantsToLeaveCar`'s unused `iTime` starts at 100 and adds `(200, 400)` (draft 0 and
  `(500, 1000)`); `CShadows::CastShadowEntityXYZ`'s unused `MAX_COLL_DIST` is 2.0f (draft 10.0f);
  `Interior_c::Office_PlaceEdgeDesks`/`Office_PlaceDeskQuad`'s `pedChance` is 70 (dead argument, draft 0).
- Order and sign: `CMenuManager`'s constructor calls `SetDefaultPreferences(27)` first and `(4)` last (same case);
  `CPopulation::AddPed` tests `WEAPONSFORALL || MAYHEM` (the first call owns the shared GOT load);
  `CPlayerPed::MakeChangesForNewWeapon` sets `ASSOC_RUNNING` then `ASSOC_FADEOUTWHENDONE` in two calls (draft one
  call with 9); `CHeli::ProcessControl` adds `GetUp() * -30.0f`, `CWaterCannon::PushPeds` adds `-0.3f * speed`,
  `IntersectEntityRenderTriangleCB` scales `-*collNormal` by 0.028f.
- Locals: `CBoat::PreRender`'s `nCompStatic` is 8/10 and `nCompMoving` 9/11 (the names were swapped);
  `FindLeastFavoriteRadioStation` loops an `int` from 1; `FinishedPlayingScannerDialogue`'s `i` is an `Int16`
  declared first; `FindNumCarriagesPulled` counts from 0; `ComputeCrapRoute`'s `crapRouteMag` is 2.0f (so
  `crapRouteHalfMag` 1.0f; the 0.35f is now a literal); `FurnishKitchen`'s `bottom` is 0.

**Learned:**

- Most constant differences are not wrong values: a `GetRandomNumberInRange` range shifted by an addend
  (`R(0, 4000) + 4000` against `R(4000, 8000)`), flags merged into one test (`IsFlagSet(0x40) && !IsFlagSet(0x2000)`
  is one `and #0x2040`, so the pairing shifts), operand order (`Get(MS_JoypadLookY)` before `Get(MS_InvertLook)`),
  and loop counters' or flags' shapes. Width differences in a random range are the ones to check first.
- An inlined callee's parameter the draft's body doesn't use seems to read `const=0` in our DWARF whatever the caller
  passes (`rtbmp`'s `category`, `baintogl`'s `allocatePixels`): against a `const=1` in the original, that's the
  original's body using the parameter, not a wrong argument.
- A local's single value in the original that the code can't show (`rtcharse`'s `size` 16 where the code stores
  128; `CPhysical::ApplyFriction`'s `TWEAK_FRICTION_SPARK_MOVESPEED` 0.25 where the code multiplies by 12.5) is
  the start of a computation the compiler folded; reconstructing it is a guess, so those stay as they are.

**Next (after the open PRs merge):** `CGroupEventHandler::ComputeFleePedResponse`'s `GetRandomNumberInRange(3000,
6000)` (draft `(0, 1000)`, another width), `ChooseComponent`'s range starting at -1 (draft 0),
`CFireManager::Update`'s float range max 2.5f (draft 1.0f), `CPlane`'s `CDoor::Init(nDirn 3, nExtraFlags 16)`
(draft `19, 0`), `CAEFrontendAudioEntity::AddAudioEvent`'s `SetAudioEvent(47)` (draft 49), `CWorld`'s
`ProcessVerticalLineSectorList_FillGlobeColPoints` `Sign` 1 (draft -1) and the Camera locals (signs of
`MaxRotationDown`, `CamDirection` -101 against -1000). Hints left for others: `CMatrix::Scale`'s `i` steps by 4 in
the original (`=0 =4`; matrix.h's indexing is unconfirmed), `CVehicle::AddUpgrade`'s descriptor call sees 3
(`BONNET_DAMAGED`) where ours sees -1 (FAKEMATCH #735's case order).
