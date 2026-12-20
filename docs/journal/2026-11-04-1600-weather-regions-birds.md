# 2026-11-04: the weather regions and bird types get the DWARF's names (#310)

**Done**

- **The weather regions:** `weather.h`'s region enum had invented names, `WEATHER_REGION_*`, which aren't in the
  DWARF. The DWARF's anonymous enum (`weather.h:29`) spells them `WEATHERREGION_DEFAULT` 0 to `WEATHERREGION_DESERT`
  4, and every use is renamed (weather, streaming, Wanted, carctrl, Population, AEGlobalWeaponAudioEntity).
- **The numbers left:**
  - birds.cpp's `WeatherRegion == 4` is `WEATHERREGION_DESERT`.
  - gangwars.cpp's `== 1` is `WEATHERREGION_LA`.
  - `CCustomCarPlateMgr::GetMapRegionPlateDesign`'s cases are `WEATHERREGION_LA`/`_SF`/`_VEGAS`/`_DESERT`.
- **The bird types:** `CBirds` gets the DWARF's anonymous enum in the class (`birds.h:117`), `SEAGULL`/`VULTURE`/
  `PIGEON`. `CBirds::Update` picks seagulls near water, vultures in the desert and pigeons elsewhere, and its and
  `CreateNumberOfBirds`' `switch (Type)` cases now say so.
- Checks: `make` is identical, and the format check passes.

**Learned**

- Earlier "checked, not claiming" notes on #310 and #386 said these numbers had no DWARF names. They do, and both
  notes are corrected on their issues. Searching the DWARF by a guessed prefix (`BIRD_`, `WEATHER_REGION`) missed
  them. Listing every DWARF enumeration type whose enumerators appear nowhere in `src/` finds them reliably: 123 such
  enums have a header in `src/` (2026-11-04).
- gangwars.cpp's `State == 0` may be the DWARF's `GW2_*` enum (`gangwars.h:61`). It's left for its own chunk.
