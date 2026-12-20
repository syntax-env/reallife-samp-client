# 2026-11-02: Logic audit 2: wrong local constants found with dwcmp --loclists

**Done:** triaged the 310 own-local hits of part 1's filter (`dwcmp.py --inlined --loclists` over every object built
from `src/`, both sides holding constants with different values; journal `2026-11-02-0659-...`), the ~200 flag and
loop-counter shapes it left included. Part 1's table covers 25 of them and 56 are in files of open PRs (listed in the
PR). For the rest, a script looked for each one-sided value in our source: a value our source spells (an enum, a
macro or a literal in another branch) is a shape difference in code that matches; the others were checked one by one
with `tools/anno.py`, `tools/locals.py` and the source. Fixed, `make` identical, `--check-src` 558/558, each
function's location list checked again with `dwcmp.py --loclists`:

- `MobileSettings::Initialize`: `desiredResolution` is a width (800, 960, 1120, 1280) and the percentage is
  `(desiredResolution - 640) * 100 / (GetMaxResWidth() - 640)` (the draft had the folded 16000..64000).
- `CWaterLevel::CalculateWavesForCoordinate`: `Val1`/`Val2` are the highlight's scale and offset (8, 5), not the
  clamp's bounds (0, 0.99).
- `CAutomobile::ProcessBuoyancy`: `COLOR_SCALE` is 0.45f (114.75f = 0.45f * 255); the directional half is a literal.
- `FlowScreen::Render`: `fTop`/`fHeight` (7, 12) place the "presents" sprite, `atY` is 456 (text at `atY - 25`).
- `CAEWeaponAudioEntity::PlayMiniGunFireSounds`: `fRolloffFactor` is 1.0f, the call passes `0.66f * fRolloffFactor`
  (as `PlayGunSounds`).
- `CAEPedAudioEntity::HandlePedJacked`: `AttackingSoundID` and `AttackedSoundID` were swapped (as `CBoat::PreRender`'s
  in part 1).
- `CCarGenerator::DoInternalProcessing`: `iSetDriver` is -1 or 4, the value passed to
  `SetUpDriverAndPassengersForVehicle`, not a 0/1 flag.
- `CPostEffects::InfraredVision`: `r`, `g`, `b` are the last quad's 255, 64, 255; the filter quads use `colour`
  directly (found with the related "original constant, ours no location" check below).
- Dead or unused values: `CVehicle::FirePlaneGuns`'s `bSimultaneousFire` is true, `CEntryExit::GenerateAmbientPeds`'s
  `PedsToSpawn` starts at 5, `CPopulation::AddPedInCar`'s `door` at -1, `CPed::RemoveWeaponWhenEnteringVehicle`'s
  `nDoDrivebySlot` at 55 (`WEAPONTYPE_UNIDENTIFIED`, also the test).
- Loop bases: `_rpSkinPipelinesDestroy`/`Create` count `pipeline` from `rpSKINOPENGLPIPELINEGENERIC` (index
  `pipeline - 1`), `CTrailer::ProcessEntityCollision`'s support loop from 0 (`[i + 4]`),
  `InitialiseControllerActionNameArray`'s `ndx` from `widget_camera` (as `Action` at line 248 of the same file),
  `CPad::Update`'s steering buffer from 8 down (`[C + 1] = [C]`), `InfraredVision`'s `i` from 0 (`n = i + 1`).

**Learned:**

- In byte-matching code a constant difference can't change behaviour; what's wrong is the source's spelling: a
  folded expression (`desiredResolution`, `COLOR_SCALE`, `Val1`/`Val2`, `atY`), swapped names, or a loop's index base.
  The PC port gets the same values either way, but the source now reads as the original's.
- One-sided values whose constant our source already spells (in an enum, a macro, another branch) were all shapes:
  which `DBG_VALUE`s survive the merges and selects differs, not the value. A script that greps the source for the
  literal sorts 310 hits down to ~90 worth reading.
- Loop counters whose only DWARF value is `const=N` with N not 0 (59, 8, 1) are loops written from another base; the
  rewritten loops all compiled to the same code.
- A related check part 1's filter skips: locals the original gives a constant (`const=` or `=N`) where ours has no
  location at all (303 of them: `loc!` entries whose `ours` line is `-`). Most are dead initialisers our draft leaves
  out (`bool bFound = false;` written as `bool bFound;`), harmless; `InfraredVision`'s `r`/`g`/`b` was a real
  spelling difference. Not reviewed one by one.

**Left (unconfirmed):** `CAEAmbienceTrackManager::UpdateAmbienceTrackAndVolume`'s `NewAmbienceTrackID` (the original
also lists RIOT 166 and BISTRO2 144, `fMaxAudioZoneVolume` -12f, `fWaterAmbienceFrequencyScalingFactor` 0: dead
stores whose place is unknown), `CPedStats::LoadPedStats` (`CurrentPedStat` const 43 and a local `i` const 0 at line
3169 the draft lacks), `CVehicle::FillVehicleWithPeds` (`i` const -1, `bAddOne` const 0), `CPlayerPed::ProcessAnimGroups`
(`nGroupChoice` const 0, ours 54: probably an offset from `ANIM_PLAYER_PED`), `CRadar::AddBlipToLegendList` and
`TextureListingContainer::CreateRaster` (switch and select lowering), `CTaskSimpleFight::ChooseAttackPlayer`
(FAKEMATCH #1072).

**Next:** the hits in files of open PRs (the PR's second table: `CBike::DamageKnockOffRider`'s `fScaledTop` and
`fScaledBottom` look swapped, `CBike::PreRender`'s `fOutsideVector` sign, `CCam::LookRight`, `CPlane::VehicleDamage`'s
`i` from 12, the Camera ones part 1 listed), and the "ours has no location" list above.
