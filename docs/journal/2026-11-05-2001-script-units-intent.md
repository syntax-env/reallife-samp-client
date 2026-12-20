# 2026-11-05: intent read of script5, script6, script7 and script13

## Done

- Intent pass over the command handlers of `script5.cpp`, `script6.cpp`, `script7.cpp` and `script13.cpp` (#1571,
  #1572, #1573, #1568), bytes unchanged on both builds:
  - every `case` label of a `switch (CurrCommand)` in `script5`-`script7` (whose compile units lack `commands.h`'s
    enum, so the labels stay numbers) carries the command's name from `commands.h` as a comment;
  - comments on what isn't obvious: `UpdateCompareFlag`'s AND/OR states, the SCM header's GOTO chain, mission
    scripts loading after the main script's 270000 bytes, the tyre numbering of bikes, a heli's rotor speed kept in
    `m_aWheelAngularVelocity[1]`, the vehicle-on-fire test, the mission skip menu filled by
    `COMMAND_DISPLAY_TEXT_WIDGET`;
  - names the units' DWARF backs: `STRFLAG_MISSION_REQUIRED` (script7) and `STRFLAG_LOADSCENE` (script13, the
    `RequestObjectsInDirection` flag), `CCheat::TAXINITRO_CHEAT`, `TASK_PRIORITY_PRIMARY`,
    `COMMAND_TASK_PLAY_ANIM_SECONDARY`; script7's and script13's `STRFLAG_*` enum is now in our objects as in the
    original's;
  - `CWeapon::GetWeaponType()` where the original inlines it (dwcmp's `calls-missing`);
  - DWARF locals the original has: `DrawDebugCube`/`DrawDebugAngledCube`'s eight unused `CVector`s,
    `ClearSpaceForMissionEntity`'s unused `pModelInfo`, `clothesId` not `const`, and
    `COMMAND_CREATE_SCRIPT_ROADBLOCK` through the function's `FirstX`..`SecondZ` instead of two `CVector` locals.

## Learned

- **Unused function-scope locals say where the original used them.** `ProcessCommands1200To1299` declared
  `FirstZ` and `SecondZ` but nothing used them, and the original's DWARF gives each a one-entry location list (in
  `d2`, `d5`; `FirstX`'s has two entries: the roadblock and the set piece). The roadblock case's line table (loads at
  lines +5 and +11, the flag at +13) fits six assignments in two groups of three; with them, `dwcmp`'s `extra:`
  `Corner1,Corner2` went and the bytes stayed. `dwcmp --loclists` entry counts are a cheap pointer to which case
  used a local.
- **arm64 tells a bit copy from a float copy.** `ScriptParams[0] = *(Int32 *)&Temp.x` and
  `*(float *)&ScriptParams[0] = Temp.x` compile the same on armv7 but not on arm64 (another branch layout): the
  original copies the bits there, and the source keeps it with a comment.

## Next

- `script5.cpp`: the original unit's DWARF has `RwTextureAddressMode`, ours doesn't (no use found);
  `UpdateCompareFlag`'s abstract DIE has no local (ours declares `UseResult`).
- `script13.cpp`: `CDecisionMaker`'s nested `MAX_NUM_DECISIONS` enum (`PedIntelligence.h:1008`, 41) is the array
  bound our header spells as a number; `ReadInt8FromScript`'s inline has a local `OneByte` in the original
  (`script.h`, which open pull requests change).
