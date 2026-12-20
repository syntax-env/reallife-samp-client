# 2026-11-01: FileLoader_overlay (#137) builds from src/: ReloadPaths, CObjectData::Initialise and LoadScene match

A third pass over chunk #137, the chunk's only unit: 52/55 → 55/55, and `Code/Core/FileLoader_overlay.cpp` moves from
`wip/` to `src/`. `make` is identical. `LoadScene` matches through a guessed dead statement (FAKEMATCH, #1142).

## Done

- **`ReloadPaths` matches**: the DWARF's initialisers (`int32 lineNum = 0;`, `int32 currentMlo = 0;`,
  `int32 pathNode = -1, pathId;`) and a dead `lineNum++;` at the end of the `status != LOADING_NOTHING` branch
  (after the "end" test's if/else). Lead from the Init_overlay pass (#1137, `LoadMeleeData`'s dead `lineNo++`), but
  here the place differs: at the end of the loop body it is 12 bytes long, after the switch 4 bytes short; at the end
  of the else or of the path case it matches (the else is the reconstruction). The path keyword test is spelled
  `*pLine == 'p' && *(pLine + 1) == 'a' ...` (columns 21, 24, 42...). Symptom:
  `docs/symptoms/dead-counter-at-the-end-of-a-loaders-status-branch.md`.
- **`CObjectData::Initialise` matches**, with three fixes from the DWARF and line table:
  - no `CObjectInfo &info` reference (the DWARF has none; the columns spell `ms_aObjectInfo[nObjectIndex].member`
    everywhere): this fixed the LSR base (entry + 0x28). Symptom: `reference-to-an-array-entry-moves-the-lsr-base.md`.
  - The search loop is `loop = 0; while (loop < nObjectIndex && !bFound) { if ((...) && ...) { bFound = true;
    SetDynamicIndex(loop); } else loop++; }` (3574:32 is the while's `&&`; `bFound = true` at 3600): with it, bFound
    comes out as the DWARF's constant 1.
  - The CamAvoid tests are `== 0` with the branches swapped (SetDynamicIndex(1) is inlined at 3558, (0) at 3560):
    `!x` doesn't if-convert. Symptom: `if-order-from-inlined-call-lines.md`.
  - A logic slip: `ms_aObjectInfo[0]`'s air resistance and elasticity are 0.99 and 0.1 (the vld1 from the literal
    pool), not 99999.
- **`LoadScene` matches (FAKEMATCH, #1142)** with a dead `pEntity = NULL;` after its switch. Any statement there
  works (a dead counter, `pLine = NULL;`, `status = status;`; also at the end of the else or in the path case) and
  leaves the DWARF exactly as the original's (`tools/dwcmp.py --loclists --frame` agrees, pathNode's location list
  included), but LoadScene's DWARF has no unused local to say which statement it was.
- DWARF fixes without byte changes: `FindPedRaceFromName` (`char CharToInspect` at function scope, `Int32 C` the
  loop counter), `ScaleLODDistance`'s local is `info`, `PrintGapsInModelInfoArray`'s `i = 0` and `start = -1`.
- Moving to `src/`: `SetupCommonData`'s `infos` table must be a plain local (a `static` or `const` one is a
  `_ZZ...E5infos` symbol the original lacks: `const-local-array-becomes-a-local-symbol.md`), and `Initialise` is
  defined at its DWARF line's place (before `ScaleLODDistance`), the two `LoadCdDirectory` the other way round, so
  the string literals come out in the original's order (`string-literals-follow-definition-order.md`).

## Learned

- LoadScene's swapped latch phis have the same cause as ReloadPaths': a join block after the switch that lives until
  SimplifyCFG folds it. An `if(status == LOADING_IGNORE) break;` before the switch instead of the case's `goto` (it
  also fits lines 2316-2317) changes nothing. Its LoadLine call's column 18 is only `while ((`.
- The unit's `.text` order is first-reference order (LoadLevel's calls), not source order; its DWARF lines give the
  source order, which decides the strings' order.

## Next

- LoadScene's real dead statement (#1142).
- `tools/dwcmp.py --loclists` still lists hints in this unit (LoadEntryExit's zeroed floats, LoadCdDirectory's
  `isValid` =0 =1 =0, FindRelatedModelInfoCB's missing `pGeom` block).
