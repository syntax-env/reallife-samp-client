# Store-order FAKEMATCHes: unchained stores, memsets and missing locals

## Done

- Read LLVM 5's source at r300078 (the Android clang is r300080) for the store-order family: `DAGCombiner.cpp`
  (`findBetterNeighborChains`, `GatherAllAliases`, `MergeConsecutiveStores`), `ScheduleDAGRRList.cpp` and
  `MemCpyOptimizer.cpp`, and checked what they predict with small test functions compiled by `tools/cc.sh`.
- Fixed four cleanup issues (the functions still match, `make` identical):
  - #205 `CMatrix::Rotate`: written with the DWARF's locals, `float mat[9]` (lines 470-472) and `float tmp[12]`
    (475-486, then stored on 488-491); `mat[2] = -say * cax;` (a negated factor). No permuter order needed.
  - #207 `CQuaternion::Set(float, float, float)`: the DWARF's `cx`..`sz` and the four products in its order, then
    `w`, `x`, `y`, `z` (lines 59-75).
  - #217 `CCopPed::AddCriminalToKill`: the line table's order. The two flags RMW one bitfield word pair, so line 620
    has the loads and 624 the stores; the columns (42, 44: the `=`) say `bWantedByPolice` is on 620 and
    `bCullExtraFarAway` on 624. Written that way it matches; the two flags fold into one `orr` each way, so the old
    order matched too and the issue's "the one order of 24" was wrong.
  - #637 `CWorld::RemoveFallenPeds`: not a workaround. The inlined `SetMoveSpeed` kept after tail merging is on line
    4071, before the else arm's `Teleport` (4075), so the original calls it in both arms.
- `tools/storeruns.py` (new): a function's runs of stores to one object with lines, and the order the unchaining rule
  gives back for the source.
- Symptoms: `store-order-from-unchained-stores.md` (4.3), `permuter-order-stood-in-for-dwarf-locals.md` (4.6),
  `tail-merged-call-keeps-the-first-branchs-line.md` (4.11); a paragraph in `docs/toolchain.md`.

## Learned

- **The empirical "two stores come out reversed" rule is the DAG combiner.** After a call (or a store through another
  pointer, or a block start) it re-chains a run of stores to one base past each other; the first store already hangs
  where the others are moved to, so it keeps its chain, and the flattened token factor lists it after the second.
  The bottom-up list scheduler releases the stores in that order and breaks ties by queue order, so `a b c d` comes
  out `b a c d`. `GatherAllAliases` stops after 18 nodes (depth > 18 returns the original chain), so in a run of 60
  constant stores to `t->f[2*i]` the pairs 1/2, 20/21, 39/40 and 58/59 come out swapped (test function, confirmed);
  a store through an unknown pointer in the middle starts a new run with its own swap.
- Stores of computed values follow the scheduler's priorities (Sethi-Ullman number, latency), not the rule.
- `MergeConsecutiveStores` merges only stores sharing a chain, sorted by offset from the lowest, and the merged store
  takes the lowest one's line.
- MemCpyOpt (`tryMergingIntoMemset`) scans forward from a store (or a memset) of a byte-splat value over stores of the
  same byte value (anything touching memory, or another value, stops it), merges ranges of 4+ stores (or profitable
  ones) into a `memset` *inserted after the last instruction it scanned*, with the debug location of the range's
  first store after the scan's start (the second store in IR order, or the first one after a memset that started the
  scan). Several store instructions with one `line:column` are such a memset.

## Still open (notes on the issues and in the FAKEMATCH comments)

- #442 `CAEScriptAudioEntity()`: all 180 orders keeping the DWARF's line grouping differ only by where `m_pCrane` is
  stored. The stores are in the AudioEngine global's static constructor, one long run with the other members'
  constructors; the difference is probably in those.
- #530 pedless `CAEPedSpeechAudioEntity::Initialise`: the five bools are one 5-byte memset (both its stores are
  3089:19), started from the `m_NextTimeCanSayPain` memset, so `m_bPlayingSpeech = false;` is the first bool
  statement; every bool order gives the same code. Left: the original stores `m_bFemale` (3098) before `m_PedType`
  (3096), which the rule only gives if `m_PedType` keeps its chain.
- #576 `CCamera::Init`: the original's `vst1` at 0x230 is the DAG's merge of the four Z extras, so the three ground
  values weren't on the Z extras' chain when it merged; lines 3996-3998 have no code, so only `OneZExtra`'s line
  (3995) is known. Putting the other three after `ZCloseIn` gives the original's store sequence but merges from
  0x224.

## Next

- For #530 and #576, find what keeps one store on its chain: a store or load through another pointer between them
  (it may alias), or a run long enough to reach the 18-node limit. A debug build of LLVM 5's `llc` on our IR
  (`-emit-llvm`) would show the DAG combiner's steps; building it means running LLVM's build scripts, so ask first.
