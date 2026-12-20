# 2026-11-03: WidgetPlayerInfo.cpp's camera weapon modes from the DWARF (#303)

**Done**

- `CWidgetPlayerInfo`'s weapon-change test: the nine `TheCamera.PlayerWeaponMode.Mode` literals are the DWARF's
  `CCam::MODE_*` values (`MODE_SNIPER` 7, `MODE_ROCKETLAUNCHER` 8, `MODE_M16_1STPERSON` 34, their `_RUNABOUT` 39/40/42,
  `MODE_CAMERA` 46, `MODE_ROCKETLAUNCHER_HS` 51 and `MODE_ROCKETLAUNCHER_RUNABOUT_HS` 52): the aiming modes in which
  the weapon can't be changed.

**Next**

- #303's other files.
