# 2026-11-03: fluff.cpp corona constants from the DWARF (#312)

**Done**

- `CPlaneTrails`' three corona calls: `(UInt8)1, 0, ..., 0, 0` are `CCoronas::CORONATYPE_HEADLIGHT`,
  `FLARETYPE_NONE`, `LOSCHECK_OFF` and `TRAIL_OFF`; trafficlights.cpp's corona gets the last two as well.
- `Coronas.h`: two more of the DWARF's anonymous enums nested in `CCoronas` (the original's lines 95 and 104),
  `LOSCHECK_OFF/ON` and `TRAIL_OFF/ON`.

**Learned**

- The DWARF has no enumerators for the corona's reflection type (searched `REFL*`), so those arguments stay literals.

**Next**

- Other units' `RegisterCorona` calls can use the same four enums.
