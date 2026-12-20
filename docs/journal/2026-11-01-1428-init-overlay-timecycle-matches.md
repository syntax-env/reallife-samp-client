# Init_overlay: CTimeCycle::Initialise matches; LoadMeleeData's gap narrowed down to greedy

Chunk #138 (`wip/Code/Core/Init_overlay.cpp`), with the debug-compiler traces (`cc-debug.sh`, `-print-after-all`,
`-debug-only=regalloc`) and IR surgery (`-emit-llvm-uselists`, codegen only with `-disable-llvm-passes`).

**Done:**

- `CTimeCycle::Initialise` matches (the unit 37 to 38 of 40 with the static initializer and the emitted constructor).
  The colour-grade loop's counters swap roles: `for (Weathers = 0; Weathers < 23; Weathers++) for (i = 0; i < 8; i++)`
  with `m_vRedGrade[i][Weathers]`. Found from the latch compare's location, 3745:17: with `for` at column 3 the `<`
  lands there only for a one-letter counter, and `i` is the only one in the DWARF. The narrow `Weathers` (Int16)
  is then the outer counter, which changes the inner IV's widening and its use list after GVN, and LSR expands the
  colour addresses red, green, blue as the original (the 2026-11-01-0455 entry's `uselistorder` surgery). Symptom:
  `docs/symptoms/nested-loop-counters-swap-roles.md`.

**Learned (LoadMeleeData, still 1420 against 1436):**

- The original tests `'#'` first and falls through to the LoadLine latch: in switch lowering (`lowerWorkItem`,
  `SelectionDAGBuilder.cpp:9154`) a case cluster whose block is the next MBB is swapped to the end, so at isel the
  latch (`while.cond.backedge`) follows the test block. Ours puts it after the END_COMBO block: LoopSimplify's
  `insertUniqueBackedgeBlock` places it after the header's last predecessor in use-list order, and our `'#'`/`'\0'`
  switch is made at the second SimplifyCFG (after EarlyCSE merged the two `*pLine` loads), so its uses are newer
  than the other backedges'. The `while` loaders that match (ReadAnimAssociationDefinitions, LoadPedStats,
  LoadWeaponData) have the latch after the test block. Moving it there by IR surgery (or keeping the `||` as two
  branches) gives the original's size (1436) and layout up to the loop body, but not its registers.
- `&vecHitLevel.x` is a zero GEP that CodeGenPrepare turns into a bitcast and sinks into the sscanf block; MachineLICM
  hoists the frame address with y's and z's anyway. Making it a cross-block value changes nothing: greedy evicts it
  (spill weight 1.5e-4) for the hoisted END_COMBO and END_MELEE_DATA addresses (1.8e-4, 3.3e-4) and rematerialises
  it. The original keeps it in r5 (split around the case 3-7 block, rematerialised at its tail as `add r5, sp,
  #0x58`) and rematerialises END_MELEE_DATA's `adr` instead. What source makes greedy see that is still open.
- Columns: this file's loaders write `if(` without a space (`if(*pLine == '#' || ...)`: `||` at 20; `if(!strncmp`:
  `!` at 6), and the case-1 `for` header is 5 columns shorter than ours. Cosmetic under clang-format.

**Next:** LoadMeleeData's registers (what raises &vecHitLevel's weight or lowers END_MELEE_DATA's: compare the greedy
trace with the original's assignments, block by block); then CPedStats::Initialise follows and the unit can move to
`src/`.
