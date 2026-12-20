# 2026-11-01: streaming.cpp builds from src/ (#65)

**Done**
- `Code/Renderer/streaming.cpp` moved from `wip/` to `src/`: `make` is identical. 125 of its 127 functions match;
  `CompareRequest` and `ProcessLoadingChannel` (same size) are taken from the original (`config/nonmatching.csv`, notes
  in the file's first comment). From 110/127 (funcdiff) this session, all from the binary and the line table:
  - `RequestModelStream` (8 bytes short for four sessions): a logic slip. On the buffer-overflow break the original
    reads the *old* `totalSize` (`mov r5, r3` on that exit edge): the break is `{ totalSize -= size; break; }`, which
    InstCombine folds away (`docs/symptoms/old-value-after-a-break-is-an-undone-update.md`). That gave it the
    original's size, and with it the in-unit call encodings of nine other functions matched.
  - `RequestModelStream`'s last difference, two `mov.w #0` swapped in the preheader, is the loop's phi order (IR
    surgery: `index, totalSize, bIsLoadingLargeFile, bIsLoadingPed, i`). It needs three more phi-path allocas declared
    after `i`; the PS2 leftovers `bOnHardDrive`, `bCopyToHardDrive` and `numIndex` (`const 0` in the DWARF) give it when
    each is stored in a dead block. The block's text is a guess: FAKEMATCH, cleanup issue #1105
    (`docs/symptoms/dead-stores-to-const-locals-reorder-loop-phis.md`).
  - `GetDiscInDrive`: the `STATUS_LOADING_LARGEFILE` test isn't nested in the `STATUS_LOADING` one (line 926 has the
    same columns as 921; the original's `bne` goes to it).
  - `RequestBigBuildings`: `int32 i;` at the top, then the pool, `i = pool.GetSize();` (line 3732) and `float farPlane
    = ...` (3733), and `while (i--)`: the literal pool order.
  - `RemoveCurrentZonesModels`: `ms_pedsLoaded[i] = -1;` is inside `if (ms_pedsLoaded[i] >= 0)` (the original's `blt`
    skips the store; column 21 is one tab deeper). A logic fix
    (`docs/symptoms/branch-past-a-store-puts-it-in-the-if.md`).
  - `RequestSpecialModel`: both pool loops are `PoolIndex = ...GetSize();` then `while ((PoolIndex--) && ...)` (the
    decrement at the parenthesis, column 10, `--` at 20, `&&` at 24), and the object loop's tests are three nested ifs
    (lines 4962/4964/4966). The nested ifs fixed the ped loop's registers: a size tie between two intervals of
    different loops (`docs/symptoms/interval-size-tie-broken-by-another-loops-shape.md`).
  - `Update`: `!ms_disableStreaming && !CRenderer::IsLoadingPriority()` in that order (columns 6 and 26); the other
    order swaps two literal-pool words, which only `make` sees
    (`docs/symptoms/merged-condition-term-order-swaps-the-literal-pool.md`).
  - `LoadScene` and the other "encoding only" functions matched once the sizes did.

**Learned**
- Read the exit edges and branch targets before blaming register allocation: two of today's "allocation"
  differences were a value or a store on one path.
- The greedy queue ties on interval size, and sizes include the slot-index gaps of coalesced copies: a shape change in
  one loop can fix another loop's registers.

**Next**
- `ProcessLoadingChannel`: the error branch's store order (line table: status first, which SimplifyCFG hoists) and the
  MachineLICM order of the success loop's GOT loads.
- `CompareRequest`: Reassociate's rank tie (the first comment lists what's been tried).
