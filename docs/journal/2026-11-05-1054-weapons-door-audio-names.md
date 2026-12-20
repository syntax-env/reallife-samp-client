# 2026-11-05: Weapons, CDoor and Audio bank names (wave 13)

**Done**

- #2122 (merged): Weapons. The DWARF's anonymous enums `D_EFFECT_*` (`CObject::m_nCollisionDamageEffect`, Object.h:42)
  and `ABA_FLAG_*` (the anim blend association flags, AnimBlendAssociation.h:49) went into the shared headers; audio
  events, `WEAPONSKILL_STD`, `WEAPONSLOT_TYPE_SMG` by name.
- #2127: `CDoor`'s axes, directions, flags and states (names ours: the DWARF has no door enums).
- This PR: `SoundBanks`/`SoundBankSlots` names for every literal bank and slot argument (`IsSoundBankLoaded`,
  `LoadSoundBank`, `CAESound::Initialise`, `CAETwinLoopSoundEntity::Initialise`) in Audio chunks 2/10, 3/10 and 9/10.

**Learned**

- The `ASSOC_*` macros in `AnimBlendAssociation.h` are the DWARF's `ABA_FLAG_*` enum (same bits, other names: e.g.
  `ASSOC_HAS_TRANSLATION` is `ABA_FLAG_CANEXTRACTVELOCITY`, `ASSOC_RUNNING` is `ABA_FLAG_ISPLAYING`). The enum is in
  the header now; moving the users over and dropping the macros is left to the Animation chunks.
- `CPedIK::m_flags` has the DWARF's anonymous enum too (PedIK.h:22: `PEDIK_GUN_REACHED_TARGET` 1, `PEDIK_TORSO_USED`
  2, `PEDIK_USE_ARM` 4, `PEDIK_SLOPE_PITCH` 8, `PEDIK_EVERYTHING_USED` 16), but `Ped.cpp` and `PedIK.cpp` define local
  enums with other names for the same bits (`PEDIK_GUN_POINTED_SUCCESSFULLY`, `PEDIK_LOOKING`): putting the DWARF's
  in `PedIK.h` needs those removed first (they were in open PRs).
- Whatever a name grep of the generated headers misses, grep the enumerators in `llvm-dwarfdump --debug-info`'s
  output (wave 12's lesson) also found these.

**Next**

- AEVehicleAudioEntity.cpp (#1507), AEScriptAudioEntity.cpp and AEPoliceScannerAudioEntity.cpp (#1506),
  AERadioTrackManager.cpp (#1505), AEAmbienceTrackManager.cpp (#1501) still have numeric banks/slots: the same
  mechanical pass (a script over `IsSoundBankLoaded`/`LoadSoundBank`/`*Sound.Initialise`) applies.
- Sound IDs within a bank (`Initialise(slot, 67, ...)`) have no DWARF names.
