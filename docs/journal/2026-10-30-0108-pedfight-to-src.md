# 2026-10-30: PedFight.cpp to src/, IsWanderPathClear matched (#158)

## Done

- `Code/Peds/PedFight.cpp` moved to `src/`: 10 of 11 functions match; `CPed::KillPedWithCar` now compiles to the
  original's size (3308 bytes) and is taken from the original (`config/nonmatching.csv`). The library is
  byte-identical. The unit's three `gArse` floats are initialised (0.35, 300 and 30, from the piece's `.data`); the
  draft had them at 0, which moved them to `.bss` and broke the relink once the unit was linked.
- `KillPedWithCar`'s 8 missing bytes: the original loads `m_vecDamageNormal.z` before testing `fImpulse > 3.0f`.
  Writing the member test first, `(m_vecDamageNormal.z < -0.8f && fImpulse > 3.0f)`, gives the original's layout
  (the `fImpulse > 6.0f` half after the body). Found by moving the load into the first test's block in the IR.
- `wip/Code/Peds/PedGeometryAnalyser.cpp`: 35 of 40 match. `IsWanderPathClear` matched with `startPos`/`endPos` as
  plain copies and the call building `CVector(startPos.x, startPos.y, fHeight)` temporaries (the line table puts the
  stores on the call's line); the draft's `{ }` scope isn't needed any more.

## Learned

- What's left in `KillPedWithCar` (in its comment): register allocation in the `fImpulse > 12` path (the forward
  row and `vecDelta` swap registers across three dot products; the GVN pointer phi for `&m_vecMoveSpeed.y` isn't the
  cause: replacing it in the IR changes nothing), and one `mov.w r9, #0x31` that the original tail-merges into the
  knock-up arm. That merge happens only when the knock-up arm's blocks come last before the join (IR experiment,
  then swapping the arms in the source); the line table has the arms in the other order, so it wasn't kept.
- `GetIsLineOfSightClear(ped, ...)`'s six commuted `vadd`s come from Reassociate, which orders the operands of every
  commutative op by rank, floats included (without fast-math it only canonicalises). The source's argument order
  doesn't matter (`FromAdd(wt, v1)` compiles the same; seen in a `-print-after-all` dump: the swap happens in
  "Reassociate expressions"). `v1` is in memory and its loads in the branch rank after `t`'s products; unconfirmed
  why the original's don't (perhaps EarlyCSE forwarded earlier loads there, which ours can't across the `iSide`
  merge blocks).
- `CanPedJumpObstacle`'s result lands in r4 because that register also holds the calls' `false` arguments (the
  original has them in r5 and the result in r0). Ending with `if (...) return true;` gives the original's branches
  but 8 bytes more.
- `-Xclang -disable-llvm-passes` on `tools/cc.sh --c f.ll` runs only the backend, so an IR edit isn't undone by the
  -O2 passes (block order and pointer-phi experiments need it).

## Next

- `PedGeometryAnalyser.cpp`: `ComputeEntityBoundingBoxCornersUncached` (+4 bytes, spills) and
  `ComputeRouteRoundEntityBoundingBox` (+16 bytes, prologue register choice) must reach the original's size before
  the unit can move, with at most two same-size functions in `config/nonmatching.csv`.
