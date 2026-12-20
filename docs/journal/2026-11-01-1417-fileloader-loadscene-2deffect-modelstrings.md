# 2026-11-01: FileLoader_overlay (#137): Load2dEffect and MatchAllModelStrings match, LoadScene to size

A pass over chunk #137 (`wip/Code/Core/FileLoader_overlay.cpp`, the chunk's only unit): 46 → 50 of 55 functions
match (Load2dEffect and MatchAllModelStrings, and with them LoadLevel and AddTexDictionaries, which only waited for
the layout). The unit stays in `wip/`: four same-size functions and `CStreaming::Init2` (4 bytes over) are left.

## Done

- **`MatchAllModelStrings` matches** (4460 → 4488 bytes): the draft lacked the last line,
  `CModelInfo::GetModelInfoUInt16("imy_bbox", &MI_IMY_GRAY_CRATE);` (line 3841, found from idiff's extra call
  before the tail call). With it, "wong_dish" is no longer promoted into the literal pool (a logic slip: the game
  never set `MI_IMY_GRAY_CRATE` in our source).
- **`Load2dEffect` matches** (1836 → 1840 bytes):
  - The light case's quoted names are pointer walks on the parameter, from the columns: `while(*pLine++ != '"');`
    (1870), `pName = coronaName;`, `while(*pLine != '"') *pName++ = *pLine++;` (1873/1874:14), `*pName = '\0';`
    (1875:11), the same for the shadow name, then `pLine++;` (1884:9) before the second sscanf. `pName` (DWARF
    1851) is the destination, not a copy of `pLine`.
  - Declaration orders from the stack offsets (`tools/dwcmp.py --frame`): `colR, colG, colB, colA, shadowDepth,
    lightDirX, lightDirY, lightDirZ`, `shadowAlpha, flashiness, reflectionType, lensFlareType, flags`, and the
    interior's `width, depth, height`.
  - The frame (0x28 bytes short) needed a label after the escalator case, and the literal pool order an empty
    label before the trigger-point case: `docs/symptoms/switch-scope-locals-bypassed-by-a-later-label-keep-own-slots.md`.
- **`LoadScene` to the original's size** (1796 → 1740): the line table's structure (`if(status == LOADING_NOTHING)`
  with the keyword tests, else the "end" test, else `switch(status)`; the first keyword test an independent `if`;
  `*(pLine+1)` terms; `while ((pLine = LoadLine(id)) != NULL)`), the LOADING_IGNORE case leaving the loop (`goto`),
  and two fixes in the inlined `AddBuildingInstancesToWorld`: the condition is `!CColAccel::isCacheLoading() ||
  i < gNumLoadedBuildings` (the draft had it without the `!`: a logic slip), and `pLodModelInfo` is declared with
  `pModelInfo` at the block's top (3372/3373), not inside the `GetNumLodChildren() == 1` test. Symptom:
  `docs/symptoms/switch-condition-masked-when-status-phi-has-only-constants.md`.

## Learned

- LoadScene's last difference is two moves swapped after the path header (pathNode's 0, status's 7). Swapping the
  loop latch's two phis in the optimised IR (and compiling with `-disable-llvm-passes`) matches the function, and
  the order comes from SROA's mem2reg (unchanged through every later pass). `tools/m2rorder.py` and a brute-force
  simulation of its model find no change of up to three allocas (flipped or added) that puts status's phi first;
  ReloadPaths shows the same pair swapped in both its preheader and latch copies, so the cause is probably shared
  (some source shape of `status`/`pathNode` in these loaders). `int32 pathNode = -1, pathId;` fixes ReloadPaths's
  preheader copies but not its latch.
- `CStreaming::Init2`: the original's `SetFlag(2)` is a lone `strb` of 2 right after the `AsAtomicModelInfoPtr`
  virtual call (the inlined SetFlag's whole range, header line 160:36 like every other copy, which all load and OR):
  something makes the flags byte known there; not found.
- LoadObjectTypes' case calls sit at column 14 (five tabs and eight characters before the call); the DWARF has
  `index`, `maxIndex` and `minIndex` as constants, so it isn't `index = ...` (unconfirmed what it is).

## Next

- LoadScene/ReloadPaths: the phi order of `status` and `pathNode` (look for the alloca population that gives it).
- Init2's known flags byte; CObjectData::Initialise's LSR base (see the draft's first comment); LoadObjectTypes and
  ReloadPaths's "end" test if-conversion.
