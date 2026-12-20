# 2026-11-05: CAccidentManager's accident count from the DWARF (#324)

**Done**

- `Accident.h`: `CAccidentManager` gets the DWARF's anonymous enum (`accident.h:49`), `MAX_NUM_ACCIDENTS` 16, which
  sizes `m_accidents`. accident.cpp's four loops over the accidents use it.
- Checks: `make` is identical, the format check passes, and the unit compiles for arm64.

**Learned**

- The chunk's other units have nothing else the DWARF names that isn't in use already. Crime.cpp's
  `AddBigMessage(..., 5000, 0)` row is one of the `messages.h` row values, which #397's claim covers. Its wanted levels
  1 and 2 are plain numbers (`SetWantedLevelNoDrop` takes an `Int32`).

**Next**

- Crime.cpp's big-message row, once #397 adds the messages.h enums.
