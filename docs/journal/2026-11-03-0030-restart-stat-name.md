# 2026-11-03: restart.cpp's stat index named (#391, part)

Session: ai_2.

**Done**

- `CRestart`'s hospital and police restart searches compare each point's `WhenToUse` with stat 181, the DWARF's
  `CITIES_PASSED` (the stats enum in `Stats.h`). `make` stays identical.

**Next**

- #391: `record.cpp`, `remote.cpp` and `replay.cpp` aren't looked at yet; `restart.cpp`'s `[10]` array sizes and
  loop bounds have no DWARF name.
