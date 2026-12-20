# 2026-11-03: the popcycle enums from the DWARF; the gangs' ped group base (#336)

Session: ai_2.

**Done**

- `src/Code/Peds/PopCycle.h`: the DWARF's three anonymous enums of the original's `Peds/PopCycle.h`. They are the
  times of the week (line 13, `POPCYCLE_WEEKDAY`..`POPCYCLE_TIMESOFWEEK` = 2), the zone population types (line 20,
  `POPCYCLE_ZONE_BUSINESS`..`POPCYCLE_ZONETYPES` = 20) and the ped type groups (line 45,
  `POPCYCLE_GROUP_WORKERS`..`POPCYCLE_TYPEGROUPS` = 18). The population tables' declarations use them for their
  dimensions (`[12][POPCYCLE_TIMESOFWEEK][POPCYCLE_ZONETYPES]`, as `PopCycle.cpp` indexes them).
- `Gangs.cpp`: `ChooseGangPedModel`'s `GangIndex + 18` is `GangIndex + POPCYCLE_TYPEGROUPS`, since the gang groups
  come after the type groups. That replaces the comment saying the DWARF has no name for it. `make` stays identical.

**Learned**

- An enum's count enumerator can name an offset: CPopulation's gang ped and car groups are numbered from
  `POPCYCLE_TYPEGROUPS` up.
- CopPed's model IDs (283-287) have no DWARF names (no `MI_` variable or enumerator for the cop models).

**Next**

- The same `+ 18` is in `streaming.cpp` (`i + 18`, `Gang + 18`, `GangLoop + 18`) and `gangwars.cpp` (`Gang + 18`),
  and the population tables' definitions in `PopCycle.cpp` are still `[12][2][20]`. Those are for their own naming
  issues.
