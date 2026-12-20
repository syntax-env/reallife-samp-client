# Script units: naming from each unit's enum list (intent wave 14)

## Done

- Named the script command handlers' constants in `script5.cpp`, `script6.cpp`, `script7.cpp` and `script13.cpp`
  (#1571, #1572, #1573, #1568) from the enums each unit's DWARF carries: pickup types, wheel and camera modes,
  autopilot missions, vehicle/char/object creators, corona and point light arguments, steering modes, audio events,
  `TOTAL_MISSIONS`, `CEntityScanner::MAX_NUM_ENTITIES`, `NUMPICKUPS`. `script13.cpp`'s case labels are the
  `COMMAND_*` names (its DWARF has `commands.h`'s enum; `script.cpp` and `script4`-`script8` don't, so their labels
  stay numbers).
- Shared headers, all from the DWARF's anonymous enums: `script.h`'s `CLEANUP_*` (replacing defines; 5 and 7 are
  `CLEANUP_PEDGROUP` and `CLEANUP_ATTRACTOR`) and `SCOPE_*`, `Ped.h`'s CharCreatedBy values (`UNUSED_CHAR`,
  `RANDOM_CHAR`, `MISSION_CHAR`, `REPLAY_CHAR`: our `UNKNOWN_CHAR` was `REPLAY_CHAR`), `Coronas.h`'s `CORREFL_*`, and
  `TaskManager.h`'s primary task slots renamed `TASK_PRIORITY_*` (they were guessed as `TASK_PRIMARY_*`).

## Learned

- **A unit's enum list is an oracle for naming.** Dump the unit's compile unit from the original
  (`llvm-dwarfdump --debug-info=<CU offset> -c lib/armeabi-v7a/libGTASA.so`) and list its
  `DW_TAG_enumeration_type`s (named, or anonymous keyed by the first enumerator); do the same on
  `build/cc/<obj>` (ours, before grafting). Enums only the original has are constants our source still spells as
  numbers (or names differently: `TASK_PRIMARY_*`, `STREAMING_*`); enums only ours has are names the original didn't
  write (`script5.cpp`'s `ENTITY_TYPE_*`, now numbers again with a comment). After the edits the two lists of
  `script6.cpp` are equal; the others still lack `STRFLAG_*` (below), `script13.cpp` `MAX_NUM_DECISIONS` and
  `script5.cpp` `RwTextureAddressMode` (no use found yet).
- **Case labels don't put an enum into the DWARF**, only expressions do (clang 5 records an enumerator's type when
  it emits the value of a `DeclRefExpr`; a `case` label is folded by the switch). Checked with a probe: an enum named
  only in `case` labels is missing from the object's DWARF, one named in `x == B` is there. So a unit whose DWARF
  lacks an enum may still have named it in its case labels (and other constant contexts: array bounds, enumerator
  initialisers); only its absence from expression uses is proven. The script units with `commands.h`'s enum have
  it from `GivePedScriptedTask(..., COMMAND_...)` and `CurrCommand == COMMAND_...`, not from their case labels;
  `script.cpp` and `script4`-`script8` may well have used the names in their case labels too (unconfirmed: nothing
  in the binary tells).
- Before turning a header's defines into the DWARF's enum, check which compile units carry it
  (`llvm-dwarfdump --name=ENUMERATOR` and map the DIE offsets to their units): every unit of ours that used
  `CLEANUP_*` or the CharCreatedBy defines carries the enum in the original, so the change adds no DWARF the original
  lacks.

## Next

- `Streaming.h`'s model flags (`STREAMING_GAME_REQUIRED` and the like, defines) are the DWARF's anonymous
  `STRFLAG_*` enum (`streaming.h:107`: `STRFLAG_DONTDELETE` 2, `STRFLAG_MISSION_REQUIRED` 4, `STRFLAG_FORCE_LOAD` 8,
  `STRFLAG_PRIORITY_LOAD` 16), and its status enum (`STREAMING_NOTLOADED`...) is `STRINFO_*` (`streaming.h:89`).
  Every unit that uses the defines carries the `STRFLAG_*` enum in the original, so the switch adds no DWARF; it's a
  rename across ~35 files (Renderer's chunk).
- The other script units (`script.cpp`, `script4.cpp`, `script9`-`script12.cpp`) the same way.
