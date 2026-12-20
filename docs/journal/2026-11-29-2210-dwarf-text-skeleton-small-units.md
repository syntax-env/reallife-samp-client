# 2026-11-29: DWARF pass over Text, skeleton, PlayerPed and small Peds, Weapons, Audio and Network units

**Done.** Debug info of `text.cpp`, `skeleton.cpp`, `PlayerPed.cpp`, `PedIntelligence.cpp`, `PedFight.cpp`,
`CopPed.cpp`, `Gangs.cpp`, `NetMessages.cpp`, `BulletInfo.cpp`, `AEPedWeaponAudioEntity.cpp` and
`AEPoliceScannerAudioEntity.cpp` brought closer to the original's, bytes unchanged: locals the DWARF lists
(`SizeRead`, `pGang`), typedef spellings (`Int8`, `UInt32`, `int32`), a dropped `const` on a parameter, locals and
loop counters at the scope the original declares them in (early returns in `RsGetPresetViewDescription` and
`CAEPedWeaponAudioEntity::AddAudioEvent`, an `if` block in `CPlayerPed::EvaluateTarget`, an explicit brace block in
`KeepAreaAroundPlayerClear`), and `DoesLOSBulletHitPed` returning from each arm instead of through a `result` the
original doesn't have.

**Learned.** Inlining `CGangWars::GangWarFightingGoingOn()` into `FindNewPedType`'s condition (the original has no
`bGangWar`) changes its code, and swapping `CText::Load`'s `bReadKeyChunk, bReadTextChunk` changes three
functions: both stay as they were. A bare declaration reorder is not always free.

**Next.** `CPopCycle::Update`'s `pPlayer` (listed like a function-scope static with no location) and `CText`'s
constructor (one block holding `loop` over both loops, no `i`) need a closer look.
