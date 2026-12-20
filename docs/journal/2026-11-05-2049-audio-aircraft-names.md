# Radio, weapon audio, aircraft and pad names (#1505, #1503, #1656, #1657, #1595)

**Done**: DWARF names for the literals left after the earlier passes on these units merged.
- AERadioTrackManager.cpp's radio clicks: `AUDIO_EVENT_FRONTEND_RADIO_CLICK_ON`/`_OFF`.
- AEGlobalWeaponAudioEntity.cpp's `ReportWeaponEvent(AUDIO_EVENT_WEAPON_FIRE, ...)`.
- Heli.cpp's and Planes.cpp's bumper and door casts: `FRONT_BUMPER`/`REAR_BUMPER`, `BONNET`..`REAR_RIGHT_DOOR`.
- Planes.cpp's explosions (`EXP_TYPE_TINY` for the RC plane, `EXP_TYPE_HELI`) and missions
  (`MISSION_PLANE_ATTACK_PLAYER_POLICE`, `MISSION_PLANE_CRASH_AND_BURN`).
- Pad.cpp's `CCam::MODE_AIMWEAPON_ATTACHED`/`MODE_AIMWEAPON_FROMCAR`.

**Learned**: the `(ePanels)5`-style casts were there although DamageMgr.h already has the DWARF's enumerators.

**Next**: vehicle model indices still wait for the model ID decision.
