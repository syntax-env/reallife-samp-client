# 2026-11-01: p2altmdl.cpp and p2define.cpp build from src/ (#23)

**Done:** `src/RWMBR/SDK/src/pipe/p2/p2altmdl.cpp`: 3/3 (`_rxEmbeddedPacketBetweenNodes` through a FAKEMATCH, #1062).
`src/RWMBR/SDK/src/pipe/p2/p2define.cpp`: 27/28, with `RxLockedPipeUnlock` the same size now (1384 to 1368 bytes;
6 instructions differ) and listed in `config/nonmatching.csv`. `p2dep.cpp` untouched (still in `wip/`, 0/2).

**Learned:**
- `_rxEmbeddedPacketBetweenNodes`: the base register of the cluster-clearing loop is LSR's tie-break among three
  equally shared registers. The first one in `RegUses` wins, and that order is the use-list order of `n - 1`. GVN's
  PRE of the `flags` GEP puts it first. Shown by permuting `uselistorder` in the IR (600/600 predicted). Clearing
  `flags`/`stride` as one word or with a `memset` gives the original's order; neither has evidence
  (`docs/symptoms/lsr-base-register-from-use-list-order.md`).
- `RxLockedPipeUnlock`: the columns showed the body one level shallower than the draft. The parameter checks are
  one `if`, and the locals are declared inside the numNodes block. The inlined `PipelineTallyInputs` walks a
  `nodes` pointer (`nodes->topSortData` at column 20, `nodes++` at 823:14, its DWARF locals `nodes, i`) and counts
  the outputs down in a do-while. That alone took 8 bytes off and set the registers from the start.
- `doneNodes` and `error` are const 0 from the block's start in the DWARF: initialised where declared. A
  `doneNodes++` in the init loop makes LSR keep doneNodes as the IV (8 bytes longer). Computing it after the loop
  as `pipeline->numNodes - 1 - i` gives the original's code (a numNodes reload, then `numNodes - (i + 1)`). It also
  gives the same location list for doneNodes (const 0, then R1 for one instruction), but our rows there carry the
  statement's line where the original's are line 0, column 33 (**unconfirmed**).
- `nodeInit` and `nodeTerm` are tested as `NULL != nodeDef->nodeMethods.x` (columns 54 and 62); the other method
  pointers are tested plainly.

**Left:** `RxLockedPipeUnlock`: one add's operands (line 1767, the block-size sums) and the if-conversion of the
nodeTerm call at line 1920 (ours `itt ne`, the original `cbz`/`blx`; the identical site at 1974 is if-converted in
both). `p2dep.cpp` as its first comment says.
