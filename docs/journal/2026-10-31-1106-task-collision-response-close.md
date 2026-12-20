# 2026-10-31: TaskCollisionResponse.cpp from source (#170)

**Done:** the last ten functions of `Code/Task/TaskCollisionResponse.cpp` match, and the unit moved to
`src/` (`make` identical, with no `config/nonmatching.csv` entries). The two `Serialize` weak copies that differ
(`CTaskSimpleHitWall`, `CTaskSimpleHitFromBehind`) are discarded at link: `savegame_overlay.o` owns them. What
fixed each function:

| Function | Fix |
|---|---|
| `CTaskComplexWalkRoundCar::ControlSubTask` (472/480) | The "vehicle unchanged" path goes to the final `return m_pSubTask`'s line, and the columns put `MakeAbortable`'s `if` at depth 2. Written as `if (!m_pVehicle) newTaskType = FINISHED; else { mat; diff; if (moved \|\| turned \|\| turned) newTaskType = FINISHED; }`, then `if (newTaskType != TASK_NONE) { if (MakeAbortable) {...; return NULL;} }`, `return m_pSubTask`. The first part follows the DWARF too: `bIsPlayerToQuit = false` (its const 0) set in a nested `if`, then `if (bIsPlayerToQuit) ... else if (FOLLOW_POINT_ROUTE == GetTaskType()) { if (IsOutOfTime()) ... }` (columns 1306/1308/1309/1315/1327/1329) |
| `CTaskComplexWalkRoundCar::CreateFirstSubTask` (620/624) | Line 1276's columns give the condition's order: `!(m_pVehicle->m_nVehicleFlags.bIsBig) && l > mindist && distToClosestSide > mindist && dot > min_dot` (the `&&` at 43 and 89, `m_pVehicle` at 7). InstCombine puts the `not` second (`negated-bool-local-tested-second.md`). Also the DWARF's locals, and `CTaskComplexEnterCar::GetEnterCarStartTime` is now inline in `TaskCar.h` (the DWARF has it inlined from TaskCar.h:240) |
| `ComputeRouteRoundBigCar` (stack slots) | The original's last `ComputeClosestSurfacePoint`/`Add` reuse `v0` (sp+136), not `vTargetPos`. The tail merge with the first block's `Add(v1)` needs the same slot. Declared `CVector v0, vTargetPos;` as in the DWARF |
| `ComputeRouteRoundSmallCar` | The DWARF's locals (`distToClosestSide`, `s`, `corners`, `normals`, `dists`, `dot_dists`, `side`): `DotProduct(normals[i], m_vTargetPos) + dists[i]`, a `for (s = 0; s < 4; s++)` with `break` and `if (s == 4)`, `side` reused, `normals[side] * (0.05f - dot_dists[side])` |
| `CTaskSimpleKillPedWithCar::ProcessPed` | **A logic bug:** the lateral branch chose `iPedPushDir` 3 or 1 from `|fDistLong|`. The original tests `fDistLat > 0.0f` (line 823). Also `CModelInfo::GetColModel(m_pVehicle->GetModelIndex())` per local, `* 0.99f` on line 814, the block's `const float fCarLength` (832) and `m_vecMoveSpeed * 0.9f` then `.z = 0.0f` (838/839, 930/931). The hit-zone switch lists `case 5` first: the lookup table's holes hold the first case's value (9) (`lookup-table-hole-takes-the-first-case-value.md`) |
| `CTaskComplexWalkRoundBuildingAttempt::ComputeRoute` (1184/1176) | Four things together. (1) The DWARF's names: `v1Prime = v1 - vMoveDirNormalised`, `v2 = v1 - n`, `v2Prime = v1Prime - n`; the draft had `v2` and `v1Prime` swapped. The slots (sp+104/92) confirm it. (2) `ComputeMoveDir` as in the DWARF: `CVector w`, `w.z = 0`, `vMoveDir = m_vNormal`, `dot = DotProduct(w, m_vNormal)`, `vMoveDir *= dot`, `vMoveDir.FromSubtract(w, vMoveDir)`, `vMoveDir.z = 0`, `if (MagnitudeSqr() < 1e-8) right else Normalise`. (3) The rest of the loop body in an `else` after the early-return `if` (two bool-test polarities, `else-after-a-returning-if-moves-the-loop-latch.md`). (4) `if (1 == m_iAttempts && iBlockedSides == iMaxBlockedSides)` (the epilogue's layout). Also `fRandom` without the `+ m_iAttempts` (line 1869's `+`) |
| `ComputeRoute`, `DiveFromAttachedEntityAndGetUp::CreateNextSubTask` | Only the tail-call offsets: matched once the sizes above did |

**Learned:**

- The line table's columns pin down most of these. With `if(` written without a space, a condition's last leaf gets
  the condition's start column, every other leaf gets the column of the `&&`/`||` after it, and a `!x` leaf gets
  `x`'s column. A compare that lost its line (no row of its own) comes from instruction selection splitting an
  `and`/`or` that SimplifyCFG built. The first split branch keeps the `br`'s line and the second gets none.
- Moving one block in the optimised IR (`-S -emit-llvm`, number the values, `tools/cc.sh --c f.ll f.o -Xclang
  -disable-llvm-passes`) confirmed the polarity cause before a source shape was found. The scratch helpers that
  number an `.ll` and move blocks in one function were small Python scripts. A tool for it would help.
- A draft that matches in size can still hide a logic bug (KillPedWithCar's push direction). Check the operands of
  each compare, not just the opcodes.

**Next:** chunk #170 is done. The DWARF-locals approach and the columns should help the other near-miss drafts.
