# 2026-11-02: trafficlights.cpp constants from the DWARF (#320)

**Done**

- `CTrafficLights`: cheat 37 is `CCheat::TRAFFICLIGHTS_CHEAT` (`eCheat`, whose values 0-99 match ours), the
  static shadow's type 2 is `SHAD_TYPE_ADDITIVE`, and the corona's `(UInt8)0, 0` are
  `CCoronas::CORONATYPE_SHINYSTAR, CCoronas::FLARETYPE_NONE`.
- `Coronas.h`: the DWARF's two anonymous enums nested in `CCoronas` (the original's Coronas.h lines 92 and 94),
  `CORONATYPE_*` (0-10) and `FLARETYPE_*` (0-2).

**Learned**

- The parameters these values go to (`RegisterCorona`'s `CoronaType`/`FlareType`, `StoreStaticShadow`'s
  `Type`, `CBrightLights::RegisterOne`'s `Type`, `CPointLights::AddLight`'s type) are plain `UInt8` in the
  DWARF; the names come from enumerators the DWARF keeps elsewhere (`llvm-dwarfdump --regex --name=...`).

**Next**

- #320, no DWARF names found: the bright-light type bases 1 and 13, `AddLight`'s type 0, the corona's
  reflection type 1, `MS_Visuals` level 2 and the cycle timings (named ones would be ours, marked unconfirmed).
