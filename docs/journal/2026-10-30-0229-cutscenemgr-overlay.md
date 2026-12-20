# 2026-10-30: CutsceneMgr_overlay from source (#120)

## Done

- Decompiled the three stubs left in `CutsceneMgr_overlay.cpp`: `DeleteCutsceneData_overlay`, `Update_overlay` and
  `LoadCutsceneData_preload` (3316 bytes, the `.CUT` parser), and fixed `LoadCutsceneData_loading`. The unit moved
  to `src/Code/Animation/`: 26/26 functions match and the linked library is byte-identical.
- No FAKEMATCH. `CStreaming::EnableStreaming()` comes before `CWorld::bProcessCutsceneOnly = false` in
  `DeleteCutsceneData_overlay` because the inlined copy's `DW_AT_call_line` is 1623 (the store is 1624); the other
  order matches `funcdiff` but swaps two literal pool words, which only `make` catches.

## Learned

- `IsClumpSkinned` (`RwStuff/handy.h`) ends with `return pSkin != NULL;`, not `if (pSkin) return true;`. Every
  other user matches either way; `LoadCutsceneData_loading`'s particle loop tells them apart (the attached item
  name's address comes from the index on the no-atomic path:
  `docs/symptoms/inline-bool-helper-return-shape-splits-an-address.md`).
- `Update_overlay`'s play-status switch: cases 2 and 3 increment like case 1 and case 4 resets to 0; the merged
  store made the diff look otherwise (`docs/symptoms/merged-switch-store-read-per-case.md`).
- `LoadCutsceneData_preload` matched as first drafted from `anno.py -l`, the line table and `switchcases.py`. The
  parser's cases are written in the order of their lines (0, then 8 at lines 796-808, then 1-7 from 815); the DWARF
  lists case 8's lexical block last because block order follows the code layout. The two
  `LoadCutsceneData_postload()` calls (no `.CUT` entry, no objects to load) merge into one with line 0.

## Next

- Chunk #120 has no units left.
