# TaskGangs ControlSubTask matches; CTimeCycle::Initialise's slots traced to an IV use-list order

Chunks #173 (`wip/Code/Task/TaskGangs.cpp`) and #138 (`wip/Code/Core/Init_overlay.cpp`), with the debug-compiler
traces (`cc-debug.sh`, `-print-after-all`, `-opt-bisect-limit`, `-emit-llvm-uselists`).

**Done:**

- `CTaskComplexProstituteSolicit::ControlSubTask` matches (TaskGangs 226 to 227 of 230). Two source fixes, both
  from the line table's columns:
  - the else after `else if (m_iShagTimeLeft < 3000)` is `else if (!bPadQuitPressed) { PROS_01 message;
    m_iShagTimeLeft = 8000; } else m_iShagTimeLeft = 8000;`: the PROS_01 `pString` statement (5236:36) sits at
    the depth of the 5229/5230 statements, so there's no nested `if`. With the nested form SimplifyCFG sank the
    else-if's `m_iShagTimeLeft = 0` together with the 8000 stores (8 bytes longer);
  - `if (m_bDoSexAudio && iRand > RAND_MAX / 8)` (5304: the flag at column 9, the `iRand` compare at the `&&`'s, 23)
    gives the original's `ldrh`/`ands #0x200` flag test.
  `dwcmp` agrees. `CreateFirstSubTask` still differs only in its tail branch (placement, behind IsTaskValid's 4
  bytes).
- `CTimeCycle::Initialise` (#138): found what decides the swapped spill slots, not the source that gives it (below).

**Learned:**

- `CTimeCycle::Initialise`: round-tripping the optimised IR through codegen only (`-S -emit-llvm -Xclang
  -emit-llvm-uselists`, then `cc-debug.sh --c f.ll f.o -Xclang -disable-llvm-passes`) reproduces our bytes; adding a
  `uselistorder` for the inner IV (`%indvars.iv`, the widened `Weathers`) with the three colour groups reversed gives
  the original's bytes exactly. LSR builds its fixups from that use list, so it expands the per-colour `uglygep`s
  blue first; isel numbers the GOT loads red, green, blue and the stack slots follow. The use list is set by GVN
  (the bisect at 2620/2622 shows it change from 21 to 13 uses). A second clue: LSR's new IV increment (`add r8,
  #0x170`) takes the latch compare's location (LFTR copies the old exit condition's), column 37 (`<`) in ours,
  3745:17 in the original, whose `for` is at column 3; `for (Weathers = 0; Weathers < 8; Weathers++)` there would put
  `<` at 31 and `=` at 17, while the TIMECYC loop's inner header (3654, `++` at 44) is exactly that text. So the
  colour loop's exit compare is written differently; `++Weathers`, `!= 8` and `<= 7` didn't change the code.
  Both outer headers have their `++` at column 67 (a long header, `for (i = 0; i < 23; i++)` would put it at 23).
- `ProstituteSolicit::IsTaskValid`: CPedFlags is read through one i128 storage unit, EarlyCSE gives both tests the
  same load and SimplifyCFG's FoldBranchToCommonDest merges them; probing with each flag's word read through a
  `uint32 *` still folds, so a split storage unit alone wouldn't explain the original's two branches.
- `LoadMeleeData`'s `vecHitLevel` has no location in either DWARF (dwcmp OK); not pursued further.

**Next:** IsTaskValid's two branches (lines 4739-4746: what shape keeps the arrested test from folding);
CTimeCycle's colour-loop exit compare at 3745:17; LoadMeleeData's frame (`&vecHitLevel` kept in r5).
