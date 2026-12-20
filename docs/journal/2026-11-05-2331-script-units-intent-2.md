# 2026-11-05: intent and naming for script.cpp, script2-4 and script8

## Done

- #1563, #1569, #1570, #1575, bytes unchanged on both builds:
  - script.cpp's names that were waiting on merges (`GAMESTATE_*`, `DEFAULT_TASK_ALLOCATOR_FOLLOW_LIMITED`,
    `SWIRLS_BOTH`, `SEARCHLIGHT_STATIONARY`, `BIG_MESSAGE_TITLE`, `CPlayerInfo::PLAYERSTATE_*`), script3's
    `PROGRESS_MADE`/`TOTAL_PROGRESS` and `PLAYERSTATE_PLAYING`, and the brain types: `CScriptsForBrains`'s enum is
    nested in the class as in the original's DWARF (script.cpp, script10-12 qualify it);
  - script.cpp's 206 `GetPointerToScriptVariable(0)` are `SCOPE_DONTMATTER`: the only use of `SCOPE_*` the unit's
    original DWARF can have (the argument is unused, so every handler in this unit passed 0);
  - the script handle arrays (`GetNewUniqueScriptThingIndex`'s `ArrayToUse`) as `SCRIPT_THING_*` defines (our names)
    in `script.h`, used in script, script2-4 and script8-12;
  - every `case` of a `switch (CurrCommand)` in script.cpp, script2-4 and script8 names its command in a comment,
    as #2223 did for script5-7 (and the command numbers script8 passes to `GivePedScriptedTask`);
  - DWARF locals the original has: `ReadInt8FromScript`'s `OneByte` (script.h), script4's `UniqueId` (returned once
    at the end: the original's `return` is at the function's last line, column 2, for both the -1 and the handle),
    `Index`, `ActualIndex`, `CurrentModelIndex`; script2's `Diff`, `temp_float` (the road switches swap their corners
    with it instead of `MIN`/`MAX` locals), `CurrentTime`, `WeaponAlreadyAdded`; script3's unused `CVector`s;
    script8's `debug_string`.

## Learned

- An unused parameter still tells you the argument: when the callee ignores it, every caller in a unit still loads
  the constant, so a unit's DWARF having an enum and its calls passing one number names that number.
- A function whose every `return` shares one line and column returns one local: `GetUniqueScriptThingIndex`'s
  `return -1` and `return handle` both map to line 6192:2.

## Next

- script9-12's intent read (#1574, #1564, #1567, #1566).
- script3's `event` and `AnimGroupName` are locals of inlined helpers the draft spells out (`CEventScriptCommand
  Event` in `COMMAND_SET_CHAR_HEALTH`).
