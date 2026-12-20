# PlayerPed and PedGroup names (#1628, #1625)

**Done**: PedGroup.cpp's gang-attack lines as the DWARF's `CONTEXT_GLOBAL_ORDER_ATTACK_MANY`/`_SINGLE` (147/148).
PlayerPed.cpp's minigun loop sounds as `AUDIO_EVENT_WEAPON_FIRE_MINIGUN_AMMO`/`_NO_AMMO` (150/151), its vehicle
filter's `MISSION_VEHICLE` (2) and `STATUS_PLAYER_DISABLED` (9), and its object filter's `MISSION_BRAIN_OBJECT` (6).

**Learned**: the `STATUS_PLAYER_DISABLED` comment was there because Entity.h didn't have the enumerator yet. Now it
does, so the literal can go.

**Next**: PlayerPed.cpp's `CStats::IncrementStat(238, ...)` waits for the stat names (#2117).
