# 2026-11-03: LoadMissionPackText, third pass (#1233)

**Done**

- `CText::LoadMissionPackText` (text.cpp) still doesn't match. Its same-size FAKEMATCH changed:
  - The flags are now declared and assigned Key-first. This is what the DWARF's variable listing wants (dwcmp is
    clean).
  - The two ReadEndian failures return without `bMissionTextIsLoaded = false`. That flag is already false there.
  - The result is the original's size with ratio 0.93 (it was 0.77). Only the end differs: those two failures skip
    the store, and the other paths store from r0 instead of the original's phi in r6.
  - The row's note and the source comment say what's left.

**Learned**

- The 4 extra bytes Key-first gives come from block placement running twice:
  - MachineSink splits each failure edge for its `movs r6, #0` phi copy, giving three copy blocks.
  - Nothing merges them before placement. Each is one instruction plus a branch, under the tail-merge size of 3, and
    none falls through into the return block.
  - Placement's first layout is the original's. The inner loop is rotated so the TKEY body comes first.
  - Placement's own BranchFolder then merges the copies into the ignore loop's copy, which that layout put right
    before the return block. Any change there makes placement run again.
  - On the second run, `getFirstUnplacedBlock` picks the TKEY body because it is now first in function order. The
    body is force-placed after the inner loop's top, the flag copy block.
  - So the original's three failure copies were already one block before placement.
- The Text-first declaration matched the size by accident. It reverses the loop nest, so the preheader and a latch
  each store `[sp, #0xc]`. The If Converter's tail merge (common tail 2 plus the branch) then moves the ignore loop to
  the end of the function, and that merges the copies before placement.
- The source shape barely matters here. `goto` to one shared failure label normalises to the same IR (at the end, in
  the FileId test, inside the ignore loop's failure). So does a dead `if (ReadTextDataFromMemoryCard)` in the
  failure bodies. Only removing stores changes which predecessors SimplifyCFG sinks the store from.

**Next**

- Find what makes one IR or MIR block hold the three failure copies before placement. That needs either a copy that
  falls through into the return block in the pre-placement order, or an empty shared block that survives
  CodeGenPrepare.
- The original's line table has 4 to 21 line gaps between the ReadEndian calls (1328, 1353), their tests (1332,
  1358) and the FileId test (1317). That suggests dead memory-card code (`ReadTextDataFromMemoryCard`) around the
  reads, which could change the early CFG.
