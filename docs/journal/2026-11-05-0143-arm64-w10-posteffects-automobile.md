# arm64 wave 10: PostEffects and Automobile

Issues #1799 (PostEffects) and #1909 (Automobile), arm64 only; armv7 stays identical.

**Done:**
- **`CPostEffects::HeatHazeFX`** matches on arm64, so `PostEffects.cpp` links from source there (its row is gone
  from `config/nonmatching-arm64.csv`; #1799 closes). Two source changes, both read off the original's line table:
  - The particle loop is the `if`'s first arm: `if (!m_bHeatHazeMaskModeTest) { loop } else { debug quad }`. The
    original's lines put the loop (4736-4868) before the quad (4879-4920), and the test's row has two columns one
    apart (`4732:6` the `!`, `4732:7` the load). Same IR up to block order; the block order moved the register
    allocator's choice for `pRasterFrontBuffer`'s GOT address (kept in a register before the loop and reloaded in it,
    the way round wave 9 saw). Symptom file `arm64-not-column-shows-which-arm-comes-first.md`.
  - The rise is `hpY[i] -= (Int32)(hpS[i] * (CTimer::GetTimeStep() * 0.5f));` (4862: the `hpS` load at 32, the
    outer `*` at 41, the inner at 66, exactly 21 characters of `CTimer::GetTimeStep()` apart). InstCombine puts the
    product back in the same operand order, so only the load order changes.
- **`CAutomobile::ProcessAI`** matches on arm64: the in-air test reads the wheels first, `if (nNoOfContactWheels == 0
  && pPad && ...)`. In the original `cbz x22` (`pPad`) and the wheels' `ldrb`/`cbnz` share one row (`6339:30`): one
  condition SimplifyCFG merged (`FoldBranchToCommonDest` folds the load-free `pPad` test into the wheels' block, not
  the other way round), split back by codegen in the cheap-first order. The merged branch has no heuristic
  probability (50%, against 62.5% for `pPad != NULL` alone), which lowers the strong-grip `else`'s frequency below
  the in-air code's and places it after. Found on the IR (merging the two branches by hand into `or i1` moved the
  block exactly; a `!prof` sweep on the centre-of-mass test showed the `else` needed a frequency below the in-air
  block's). Symptom file `arm64-one-column-for-two-tests-shows-a-merged-condition.md`. Our columns now match the
  original's pattern (one column for both tests); the original's text is narrower (column 30 against our 37:
  its spacing is unconfirmed).
- `Automobile.cpp` 141 -> 142/144 on arm64.

**Learned:**
- The IR round trip of `MakeTyresMuddySectorList` and `ProcessAI` through `tools/irfunc.py` is byte-exact with the
  arm64 `contract` fix if the function's numbered values are renamed for editing (a scratch `rename.py`: unnamed
  arguments get `%vN` names and the entry block an explicit label, as wave 9's journal said). For
  `ProcessControl` the round trip isn't exact (7652 bytes against our 7644 with `-disable-llvm-passes`; 7724
  without), but the block-placement and register differences below reproduce, so it still serves for experiments.
- **Block placement on arm64 follows branch probabilities that the source's condition shape decides**: which tests
  SimplifyCFG merges (no heuristic for an `and`/`or`) and the order of a branch's successors (MachineBlockPlacement
  keeps the first of two equal-probability successors).

**Left (Automobile.cpp, 142/144):**
- `CAutomobile::ProcessControl`, the `bForceStatic` test (lines 5115-5117). IR edits that give the original's
  placement of the `bForceStatic = true` copy block and both `mov w23, wzr` blocks: `!prof` 1:2 (or lower) on the
  ratio test's branch, or the ratio branch's successors swapped (`fcmp oeq`, `br %c, label %join, label %set`) with
  1:1 weights. So the original's last branch has no FP heuristic (or one against the `set` block) and the join
  first. Source tried, all unchanged (7644 bytes, first difference +0x2b0): a sixth operand after the ratio test
  (`!bForceStatic`, `bForceStatic == false`, `!m_nVehicleFlags.bVehicleColProcessed` again, `m_vecMoveSpeed.x ==
  0.0f` again, `(GetStatus() == STATUS_ABANDONED || GetStatus() == STATUS_WRECKED)`), `!(m_aRatioHistory[3] ==
  1.0f)`, `< 1.0f || > 1.0f` (7640). `GetStatus() != STATUS_PLAYER` (7648, not folded) and `GetStatus() ==
  STATUS_ABANDONED` (7652) change the code. Column clues: the original's condition is compact
  (`m_vecMoveSpeed.x==0.0f && ` fits 5116's 68/76/94/102/120), the `bForceStatic = true` block's row is `0:5`
  (ours `0:13`, our condition's first column), so the original's condition expression starts at column 5; and
  the ratio compare is at `5117:33` with its load at 8 and the constant at 26, which looks like an `&&` after
  it (a sixth operand, or a parenthesised group) rather than the `!=`. Unconfirmed.
  Other differences there, independent of that one (they stay with the 1:2 weights): a `ldr w24, [sp, #0x18]`
  reload placed in two blocks near +0xecc in the original (one before the cheats' `tbz` in ours), and `s9`/`s10`
  swapped from +0x14b8 (the wheel loop). `tools/dwcmp.py --loclists` lists more: a local `vecTurnOffset` the
  original has and we don't; `nDriveForceCheat` is `=0 =1` in the original (ours `const=0`); `bApplyToTractor`
  `const=0` in the original (ours `=0 =1`); `bOkToChange` `=1 =0 =1` (ours `=0 =1`); `fDampRate` and
  `fTempMoveSpeed` start with `=0` in the original.
- `CPed::MakeTyresMuddySectorList` (the FAKEMATCH'd `pCar0..3`/`pBike0..1` copies): the arm64 difference is only
  the order of the eight copies' registers (zeroing in the preheader, the `csel`s of the bike arm, the `mov`s of the
  car arm, and which copy each wheel case reads). IR search on the optimised IR (round trip exact): 47 differing
  instructions to 6 with three edits: the type-test join block's phis bikes first (`%89, %92, %91` then `%96, %93,
  %94, %95, %90` of our numbering), the bike arm's `select`s in the original's `csel` order (bikes then cars:
  `%83, %80, %82, %87, %84, %85, %86, %81`), and the loop header's eight phis reordered (best `(4, 1, 2, 3, 0, 5, 7,
  6)` over all 40,320 orders). The 6 left: the first preheader zero (`x21` in the original) and the car arm's
  `mov x16, xzr` order. Not mapped to source; since the copies themselves are a FAKEMATCH (the original's DWARF has
  only `pCar` and `pBike`, and `CMaths::Abs`/`Min` where we call them are `ABS`/`MIN` macros), the real fix is the
  shape that makes the copies, not their declaration order.
