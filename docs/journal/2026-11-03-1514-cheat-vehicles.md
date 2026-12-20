# 2026-11-03: cheat.cpp's spawned vehicles from the DWARF (#390)

**Done**

- `CCheat`: the vehicle cheat's ten constructors (`CMonsterTruck` .. `CAutomobile`, and the trailer cheat's
  `CTrailer(584, 1)`) pass `RANDOM_VEHICLE` for `CreatedBy` 1 (every one's second parameter is `CreatedBy` in the
  DWARF).

**Next**

- #390: the float stats 0-119 (no DWARF enum), the weapon model IDs and the [111] array sizes (ai_2's notes).
