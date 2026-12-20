# 2026-11-30: DWARF of setpieces, stuntjump, gamelogic, darkel, restart and three SaveLoad units

**Done:** locals, scopes and initialisers as the original's DWARF has them in `Control/setpieces.cpp`,
`stuntjump.cpp`, `gamelogic.cpp`, `darkel.cpp`, `restart.cpp` and `SaveLoad/PCSave.cpp`,
`GenericGameStorage_overlap.cpp`, `GenericGameStorage.cpp`, bytes unchanged on both architectures.

**Learned:**

- A block that starts at the first statement after an early `return` and runs to the end of the function is an
  `if (...) { ... } else { rest }` (`CRestart::FindClosest*RestartPoint`), and a local whose block starts at the
  second cop of `CSetPiece::Update` is a second `CTask *pTask` declared in `if (pCopPed2) { ... } else { ...;
  return; }`. Neither changed the code or the rows.
- An unused local with a constant location (`DrawMessages`' `fAlpha`, `=1f`) has that initialiser in the original.
- `bool bSwitchOff = CGangWars::bGangWarsActive != true;` as a local gives the original's location-less
  `bSwitchOff`; the call argument it replaces had no local at all.

**Next:** `savegame_overlay.cpp`'s list is mostly COMDAT copies of the tasks' `Serialize`s (headers, not this
unit); its own few (`Load`/`Save`'s `MissionArea` flags, `CEntryExitManager::Save`'s `linkIndex`) are left.
