# 2026-11-01: streaming's gang loops match (#65)

**Done**
- `wip/Code/Renderer/streaming.cpp`: 106/127 to 109/127 (funcdiff). Two of the three functions with the wrong size
  now match, both through logic read off the binary and the line table:
  - `StreamZoneModels_Gangs`: the car-removal loop tests `ms_loadedGangs & (1<<GangLoop)`, not `requiredGangCars`
    (the original loads the global through a GOT pointer kept on the stack); the tests are nested `if`s
    (`GangLoop != i`, then the mask; `!GetCarGroupCarIsEmpty`, then the compare: lines 5725/5727 and 5731/5733 at
    increasing depths), and the appropriate-cars test is `ToBeRemovedMI == ...GetMember(A)`
    (`docs/symptoms/extra-spill-from-a-global-read-in-a-nested-loop.md`).
  - `StreamZoneModels`: the gang loop's request is an `else if` after the delete branch
    (`docs/symptoms/else-if-from-a-condition-shifted-five-columns.md`).
  - `RequestModelStream` (still 8 bytes short): DWARF-backed source with no code change: the rest of the function
    is inside `if (index != -1)` (`docs/symptoms/statement-depth-from-non-if-columns.md`), the constant locals are
    initialised at their declarations and `uint32 posn, size;`, so the locals' DWARF order is the original's.

**Learned**
- `if (`/`if(` make `if` lines useless as depth anchors; the "lines 2742-2749 one tab deeper" of the last entry
  was this: the whole request loop body is at depth 3 (corrected in the draft's first comment).
- In `RequestModelStream` the gap is the greedy allocator's split of the 0xffff constant: in ours totalSize takes
  lr first, so the constant's region split finds "no positive bundles" for lr. Reordering the loop's six phis
  (all 720 orders, IR surgery) gives 1088 to 1132 bytes but never 1116; moving the add before the stores, guards
  around the stores and a `pToLoad` loop condition don't give it either.

**Next**
- `RequestModelStream` is the last size difference keeping the unit in `wip/`; then the same-size functions (the
  draft's first comment lists them).
