# 2026-11-02: TaskCarAccessories.cpp builds from src/ (chunk #168)

**Done:** `CTaskComplexCarSlowBeDraggedOutAndStandUp::CreateFirstSubTask`, the draft's last function (196 bytes of
198), matches, so `Code/Task/TaskCarAccessories.cpp` moved from `wip/` to `src/` with all 373 functions and `make`
is identical. The fix is three null tests of `pPed->m_pMyVehicle` the original lost: one around
`PlayerAboutToExitVehicleAsDriver()` (line 5192 sits at column 4, a level deeper than its `if` at 5189 allows, so
there is a statement between), and the ones 5201's columns already showed (`V && A == 15 || V && A == 24`, keeping
the 36 columns between `m_pMyVehicle` and `pHandling`) and one more at 5210 (`V && door == RF && A == 16`).

Moving it to `src/` also needed the function definitions in the DWARF's line order (13 functions out of order, which
moved callbacks and `SetPedPosition`s in `.text`: clang places a function where it is first referenced),
`BMX_PUSHOFF_FORCE_MULT`/`BMX_PUSHOFF_START_FRAME` defined at their DWARF line (1948, before
`CTaskSimpleCarGetIn::ProcessPed`; it sets `.data`'s `$d` order in `.symtab`) and, for
`CTaskComplexGoToBoatSteeringWheel`, a `CreateSubTask` call in `CreateNextSubTask` that inlines to nothing: the
original's out-of-line `CreateSubTask` comes before `CreateFirstSubTask` (line 5827) though it is defined at 5867, and
only `CreateNextSubTask` lies between (the task type it asks for is **unconfirmed**; `TASK_FINISHED` gives the same
code).

**Learned:**
- The switch reloads came from GVN's load PRE giving up: with only the 5201/5210 null tests, one null edge reaches the
  switch block and GVN PREs `pHandling`/`AnimGroup` into it from address `0x388` (a constant, so the late SimplifyCFG
  can't drop it); with the null test before the call, a second null edge reaches it, PRE needs two insertions and
  gives up, and the late SimplifyCFG removes both null edges (`null` phi operand feeding a load in its block). Found by
  `-mllvm -enable-load-pre=false` matching the earlier variant exactly. Symptom:
  `docs/symptoms/null-paths-into-a-switch-block-stop-load-pre.md`.
- `tools/funcdiff.py` and `make compile` don't check function order or data `$d` order; a `wip/` draft that matches
  every function can still need definition-order work when it moves to `src/`. Order the definitions by their DWARF
  line first (`tools/locals.py` prints each function's line), then look at what's still out of place.
- Not resolved: line 5201's compare sits at column 8 (the condition's start) in the original, ours at the `||`; every
  variant tried (`&&`/`||` groupings, the 15/24 order) puts it at the `||`.
- With `GTASA_CLANG=linux` (ndk-clang) the unit misses `CTaskComplexGoToCarDoorAndStandStill::CreateFirstSubTask`
  (the host-sort difference already in `docs/toolchain.md`), so the library is identical only with `clang.exe`.

**Next:** none for this chunk.
