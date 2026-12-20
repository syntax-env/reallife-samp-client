# 2026-10-24: Code/Control shopping, setpieces and tag from source, stuntjump in wip (#108)

**Done**

- `shopping.cpp` (36 functions), `setpieces.cpp` (7, plus the weak copies of `CTaskComplexBeCop`'s virtuals) and
  `tag.cpp` (18) build from `src/`. `CTagManager::GetNearestTag` is in `config/nonmatching.csv` (same size, one
  register).
- `wip/Code/Control/stuntjump.cpp`: 7 of 8 functions match; `CStuntJumpManager::Update` is 4 bytes longer (its
  first comment says why).
- Headers: `shopping.h` (with the `ItemPrice`/`StatModifier` structs dwarf2h leaves empty), `setpieces.h` (the
  quarter-unit coordinate accessors, inline), `tag.h` (`TagDesc`, likewise), `stuntjump.h`; inline additions:
  `CTaskComplexBeCop`'s constructor and virtuals, `CTaskComplexWanderCop`'s destructor and `GetWanderType`,
  `CTheZones::GetLevelPlayerIsIn`; `CGarages::TriggerMessage`, `CCarAI::AddPoliceCarOccupants` and
  `CStats::ModifyStat` declared.

**Learned**

- Three new symptoms: `piece-weak-copies-of-header-virtuals`, `local-array-gets-a-symbol` and
  `switch-case-leaves-result-unset`.
- `tools/dwarf2h.py` generates anonymous `typedef struct { ... } Name;` members as empty structs
  (`CTagManager::TagDesc`, `CShopping::ItemPrice`); their members are in the full definition elsewhere in the
  CU (`llvm-dwarfdump --debug-info=<offset> --show-children`). Not fixed in the tool yet.
- Countdown loops over `ms_tagDesc` matched as `for (int32 i = ms_numTags; i--;)`, as the existing
  `countdown-loop-while-decrement` symptom says.

**Next**

- `stuntjump.cpp`'s `Update`, then another chunk.
