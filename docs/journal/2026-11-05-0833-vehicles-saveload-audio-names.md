# Vehicles, SaveLoad and Audio: intent and names (wave 12)

## Done

- #2098 (merged): QuadBike, Trailer, DamageMgr, Transmission, VehicleAnimGroupData and WaterCreatures: wheel indices as
  `eWheels`, the `DT_*` damage statuses, `HF_1GEAR_BOOST`/`HF_2GEAR_BOOST` for `cTransmission::m_nFlags`, the DWARF's
  anonymous `DOOR_TIME_*` and `ANIM_OFFSET_*` enums, and QuadBike's stoppie test on the contact counters marked as an
  original bug.
- #2103: SaveLoad's error codes (`NO_ERR_SUCCESS` ... from `PCSave.h:20`) and slot states (`SLOT_FILLED` ... from
  `GenericGameStorage.h:263`), both anonymous enums in the DWARF.
- This PR: `CAEStreamingChannel`'s track states (names ours), the DWARF's `SoundBanks` and `SoundBankSlots` enums as
  `Audio/PC/SoundBanks.h` and `SoundBankSlots.h`, Trailer's `AUDIO_EVENT_TRAILER_ATTACH`/`_DETACH`.

## Learned

- **`tools/dwarf2h.py` leaves out anonymous enums** (the generated `DamageMgr.h`, `VehicleAnimGroupData.h`, `PCSave.h`
  have none), so "no DWARF name" from the generated headers isn't conclusive: #335 was parked with "SetErrorCode's
  codes have no DWARF names" while the DWARF has all twelve. Grep the enumerators in `llvm-dwarfdump --debug-info`'s
  output (5 s to a file) instead.
- The DWARF also has whole-game enums the source tree doesn't have yet: `SoundBanks` (711 banks), `SoundBankSlots`
  (45), `ScriptAudioEvents` (`SOUND_*`, from 1000), and `AE_*` constants. The banks and slots are in now; every
  `IsSoundBankLoaded(N, M)`, `LoadSoundBank` and `CAESound::Initialise` slot argument in Audio can use them.
- `GetWheelPosn`'s wheel number follows `eWheels` (its `wheelIds` table is LF, LB, RF, RB), as the damage manager's
  wheel statuses do (shopping.cpp), but `tComponent`'s wheels are FL, FR, RL, RR: `ApplyDamage` passes that order's
  index to `ProgressWheelDamage`.

## Next

- Use `SoundBanks`/`SoundBankSlots` across Audio's other units, and name the vehicle model indices (no enum in the
  DWARF; 525, 606, 607, 610, 588...) and `CDoor`'s `m_nDirn` flags (from `CDoor::Init`'s callers) if the maintainer
  wants names of our own for them.
