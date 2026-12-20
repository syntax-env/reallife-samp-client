# 2026-11-01: FileLoader_overlay (#137): LoadObjectTypes and CStreaming::Init2 match

A second pass over chunk #137 (`wip/Code/Core/FileLoader_overlay.cpp`), stacked on #1097: 50/54 → 52/55 (Init2 is
now compiled and counted). The unit stays in `wip/`: three same-size functions are left (LoadScene, ReloadPaths,
CObjectData::Initialise), one more than `config/nonmatching.csv` should take.

## Done

- **`CStreaming::Init2` matches** (4 bytes over before): `ms_aInfoForModel[i].ClearFlags();` before `SetFlag(2)` in
  the model loop. The original's plain `strb` of 2 is SetFlag's OR on a known zero; the clear is a dead store and,
  being an inlined call without instructions, leaves no DWARF. The line table has line 4178 between the virtual call
  (4177) and SetFlag (4179). `DRAFT_STREAMING_INIT2` is gone: with every function between them at the original's
  size, `CStreaming::Init`'s tail branch resolves to the right place. Symptom:
  `docs/symptoms/flag-or-on-a-known-zero-is-a-plain-store.md`.
- **`LoadObjectTypes` matches**: dead tracking of the loaded model indices. The DWARF has `index` (-1), `minIndex`
  (0x7ffffff) and `maxIndex` (-1) as constants, and the calls of the loaders that return a model index sit at column
  14 (`index = ` after five tabs), Load2dEffect's and LoadTXDParent's at 6. With `index = -1;` before the switch,
  `index = LoadX(pLine);` in those cases and `if (index > maxIndex) maxIndex = index; if (index < minIndex) minIndex =
  index;` after it, the "end" test is if-converted as in the original. The DWARF's listing order fits
  `int32 lineNum = 0; ... int32 currentMlo = 0; int32 pathNode = -1, pathId; ... maxIndex = -1; minIndex = 0x7ffffff;
  int32 index;` with `index` first assigned in the loop. The tracking's exact shape is a reconstruction (dead code).
  Symptom: `docs/symptoms/dead-min-max-tracking-sets-if-conversion.md`.
- Shapes from the line table and DWARF with no byte change: ReloadPaths' `switch(status)` (905:5), Initialise's
  separate `loop++` (3605:11, as `else loop++;`), AddBuildingInstancesToWorld's `pModel` block (3418, which
  `tools/dwcmp.py` reported missing).

## Learned

- ReloadPaths: IR surgery over all 36 orders of the loop header's and latch's phis matches none, so its difference
  is in the CFG, not only phi order. The DWARF's constants (lineNum, currentMlo 0) and listing call for initialisers,
  which alone cost 4 bytes; a dead `lineNum++` makes it 4 bytes short with the header copies right. Probably another
  dead statement like LoadObjectTypes' (both have five code-less lines between `continue` and the status test).
- Initialise: the DWARF has `bFound` as a constant 1, and SetDynamicIndex(loop) is at 3601, so line 3600 holds
  something before it; `if (loop == nObjectIndex)` instead of `!bFound` is 32 bytes longer.
- LoadScene: the m2rorder model needs status pulled forward later than pFilename/pLine's quick-path chain allows;
  its loop's LoadLine call is at column 18 where the two other loaders have 17.

## Next

- ReloadPaths: the missing dead statement (lines 882-886 or in the switch's case).
- Initialise's LSR base (entry + 0x28) and bFound's shape; LoadScene's phi order (the IGNORE exit).
- Once two of the three match, move the unit to `src/` with the third in `config/nonmatching.csv`.
