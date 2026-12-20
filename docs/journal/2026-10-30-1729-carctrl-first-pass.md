# carctrl.cpp first pass (chunk #83)

## Done

- Drafted all of `Code/Control/carctrl.cpp` (CCarCtrl, 122 functions, 88,992 bytes of code) from scratch as
  `wip/Code/Control/carctrl.cpp`: 128 of the 138 functions the object has (with its weak copies) match, 74,348 bytes.
  The draft's first comment lists the 6 that don't (each with a `// NONMATCHING:` note) and 4 more that only differ
  in a tail call's `b`/`b.w` offset until everything before them has its original size.
- Globals and data: the unit's globals in definition order with their `.data` values (`CarDensityMultiplier` 1.0,
  `MaxNumberOfCarsInUse` 12, `bAllowEmergencyServicesToBeCreated` true).
- Headers: `carctrl.h` from the reference header; `CDebug::DebugLog` is an empty inline in `Debug.h` (the original's
  only out-of-line copy is carctrl.o's weak one); `IncreaseNumTimesUsed` clamps at 120
  (`MIN(m_NumTimesUsed + 1, 120)`, GenerateOneRandomCar's inlined copy); `gbLARiots`/`gbLARiots_NoPoliceCars`
  declared in `gamelogic.h`; `CColPoint` befriends `CCarCtrl` (DragCarToPoint reads `m_vecPosition`).
- The session wrote a skeleton (every function in source order behind `//@@ MANGLED` markers), handed ranges to
  helper agents on private copies of the file and `src/`, and merged their sections with a script (owner's version
  wins; measuring stubs, recognisable by their comments, are dropped; undrafted functions stay declared only). Three
  more rounds of helpers took the huge functions and the near misses.

## Learned

- Draft a unit's callers against undefined callees, not empty stubs: an empty stub lets clang inline it, infer
  `readnone` or drop dead arguments, and the callers shrink or lose calls (`stub-callees-change-callers.md`).
  Conversely a caller can need its callee's body: with `GenerateCarCreationCoors2` defined, clang knows it doesn't
  capture `&FromNode`/`&ToNode`/`&Result` and `GenerateOneRandomCar` matched; `ReconsiderRoute` matched only once
  `FindNodesThisCarIsNearestTo` had a body.
- Sweeping `!prof` branch weights over the emitted IR, one conditional branch at a time, finds the condition behind
  a regalloc-only mismatch: it found the `&&` operand order that matched `SteerAICarWithPhysicsFollowPath` and
  `SteerPlayerWhilstCruising` (6.2 KB). Emit with `-Xclang -emit-llvm-uselists` and check that the unmodified round
  trip reproduces the source build first (without it Racing's ratio dropped from 0.914 to 0.837).
- Hand-editing the IR and compiling with `-x ir -Xclang -disable-llvm-passes` shows which IR shape the original
  needs (`JoinCarWithRoadSystem`'s whole-word node phi, PickNextNodeToChaseCar's zext at the join).
- `0.27f * 5.4f` (0x3fba9fbf), not `1.458f` (0x3fba9fbe), is the lane width offset in four functions.
- `llvm-dwarfdump --name=MANGLED -c` prints each inlined call's `DW_AT_call_line`: statement order where the line
  table hides it (CreatePoliceChase).
- carctrl.cpp uses `ABS`/`MIN`/`MAX` macros, not `CMaths::Abs`/`Min`/`Max` (no inlined records in the DWARF, and
  the codegen differs; symptom files).
- `cbz` versus `cmp #0; beq`: LLVM 5 forms `cbz` only when nothing (a `DBG_VALUE` included) sits between the
  compare and the branch (CreateConvoy, unsolved).
- New symptom files in `docs/symptoms/` (14).

## Next

- The 6 non-matching functions (first comment of the draft), then move the unit to `src/` (check
  ThisRoadObjectCouldMove's placement: the original lays it out after FindGhostRoadHeight).
- FAKEMATCHes are listed in the PR (the cleanup issue couldn't be created from this session).
