# Switches that became lookup tables in ours

## Done

- **`CPopulation::UpdatePedCount` matches** (`wip/Code/Peds/Population.cpp`): its two switches' cases end with
  `return;` instead of `break;`. `AddPedInCar`, which inlines it, went from 1120 bytes to the original's 1240.
  The unit stays in `wip/` for its other functions.
- **Garages:** corrected `wip/Code/Control/garages.cpp`'s first comment about `CGarage::Update`.
- **New symptom file:** `docs/symptoms/switch-cases-sunk-into-address-lookup-table.md` (Family 4.1).

## Learned

- **Why `UpdatePedCount` differed.** Each case increments a different counter.
  - The original keeps one block per case, loading the counter's address and branching to a shared
    load/add/store tail. That tail is codegen's tail merging.
  - Ours sank the cases' identical increments into one block in the very first SimplifyCFG run (a phi of the
    counters' addresses). The late SimplifyCFG ("more aggressively") then turned the switch into a
    `.Lswitch.table` of addresses in `.data.rel.ro`. Even the gang case folds, since `&ms_nNumGang[type - 7]` is
    a constant per case value.
  - With `return;` in each case, the cases branch to the function's return block, whose other predecessors are
    the empty early returns. LLVM's sinking needs every unconditional predecessor to end with the same
    instructions, so nothing sinks and the switch stays a jump table.
- **The original's compiler does build address tables:** `EmuMatrices`, `skeleton` (`RsGlobal`), `skidmarks` and
  `HIDKeyboard` all match with `.Lswitch.table`s in `.data.rel.ro`. So it isn't a PIC or relocation rule.
- **`-mllvm -simplifycfg-sink-common=false` isn't the original's build:** it makes `UpdatePedCount` match, but
  about 40 matching functions in `src/` change with it (`baframe`, `bacamera`, `ImplEnvMap`, `RQES2State`, ...),
  and `curves.o`'s `CalcCurvePoint` (a `config/nonmatching.csv` entry) is no longer the original's size.
- **`CGarage::Update` (open).** Of its five inlined `CGarages::FindSafeHouseIndexForGarageType` copies:
  - The three that keep an inlined DIE (call lines 2476, 2493, 2494) are lookup tables in the original too,
    using the same `.rodata` table as the out-of-line copy. The draft's note that the original keeps all of them
    as jump tables was wrong.
  - Only the copies at 2305 (`StoreAndRemoveCarsForThisHideOut` once the door is closed) and 2344
    (`RestoreCarsForThisHideOut`) are jump tables. They map the same values as the function (decoded: 17→1,
    18→2, 24→3, …), but have no inlined DIE: the switch carries the caller's line (2305 col 11, 2344 col 13)
    and the case blocks line 0.
  - Ruled out, each tried in the real draft or a probe: writing the callee as returns, as a local with `break`,
    or with a `default`; a `?:` chain at the call site; the same call in both arms of an `if`/`else`; turning
    sinking off (no change to `Update`'s jump-table count; it gets worse).
  - Something at those two call sites rebuilt the switch outside the inlined scope; what, is unconfirmed.

## Next

- Find the shape of `CGarage::Update`'s two sites (lines 2305 and 2344). The DIE-less switch with caller line
  numbers is the lead: a pass that merges or rebuilds the switch at the call site.
- Other drafts whose switches become `.Lswitch.table`s where the original has jump tables: try `return;` per case.
