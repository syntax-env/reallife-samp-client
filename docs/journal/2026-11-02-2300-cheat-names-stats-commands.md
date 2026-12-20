# 2026-11-02: cheat.cpp names; the stats and script-command enums from the DWARF (#390, part)

Session: ai_2.

**Done**

- `src/Code/Control/commands.h` (new): the script commands, the DWARF's anonymous enum from the original's
  `Control/commands.h:22`, `COMMAND_NOP` (0) to `COMMAND_IS_HID_PRESSED` (2704), with no gaps.
- `src/Code/Core/Stats.h`: the integer stats' indices, the DWARF's anonymous enum from the original's `Stats.h:189`,
  `PEOPLE_KILLED_BY_OTHERS = 120` to `MAX_INT_FLOAT_STATS` (343), with no gaps. It replaces the header's claim that
  the stat names aren't in the DWARF, and its gta-reversed `STAT_DAYS_PASSED_IN_GAME` (134), which is `DAYS_PASSED`
  (`Clock.cpp` uses it).
- `cheat.cpp`: `DebugHelpSystem`'s 2680-2688 are `COMMAND_PRINT_HELP_FOREVER_CONDITIONAL_*`, its steer modes 0/1/2
  are `MobileSettings::SM_ANALOG`/`SM_DIGITAL`/`SM_FLICK`, and the cheat counter's stat 137 is `TIMES_CHEATED`.
  `make` stays identical.

**Learned**

- The DWARF does have the stat and command names, as anonymous enums: search the enumerators by value
  (`llvm-dwarfdump --debug-info`, then the `DW_TAG_enumerator` whose `DW_AT_const_value` matches). Other units still
  spell stats (`IncrementStat(126, ...)` in `Weapon.cpp`, and others) and script commands (`case 2361:` in the
  `script*.cpp` files) as literals; both enums are now there for their naming issues.
- No DWARF names were found for the weapon model IDs in `GiveWeaponsCheat`-style `RequestModel(331, ...)` calls (no
  `MODEL_`/`MI_` enumerators with those values).

**Next**

- #390: the model IDs (invented names, marked unconfirmed, or left as they are) and the `[111]` array sizes
  (`NUM_CHEATS` is declared after the arrays in `CCheat`).
