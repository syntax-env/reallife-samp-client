# 2026-10-31: TaskGangs near-misses (#173) and script12's case 2361 (#98)

**Done:** `wip/Code/Task/TaskGangs.cpp` went from 220 to 222 of 230 matching functions; both "register allocation"
near-misses were slips in the draft, found with `tools/dwcmp.py` (the version from #915 that compares inlined calls),
`tools/locals.py`'s inlined-call lines and the line table's columns:

| Function | What fixed it |
|---|---|
| `CTaskSimpleGoToPointFine::SetBlendedMoveAnim` | A logic slip: the walk, run and sprint branches store `pPed->m_eMoveStateAnim` (0x53c), not `m_eStoredMoveState` (0x540). Also from the columns: `if (bIsDucking) { if (GetTaskDuck(false)) {...} }` nested (1742 one tab deeper), `if (fSpeed > 1.0f) fSpeed = 1.0f;` (no inlined `CMaths::Min` in the DWARF), `pIdle = CAnimManager::BlendAnimation(...)` (the call at column 12 under three tabs is after `pIdle = `), the rest of the function in an `else` of `if (m_moveBlendRatio == 0.0f)` (1813 at two tabs), and `SetFlag`, `SetBlendAmount`, `SetBlendDelta` in that order (the inlined calls' lines) |
| `CTaskComplexGangFollower::ControlSubTask` | The DWARF has `SetGoToPointDistance` (1220) after `xyoffset->SetOffset` (1218): that order alone gave the original's spill of `&m_flags` and the 8 bytes of frame. Also from the DWARF: the `fGotoTargetDistSqr` test's branches the other way round (the `Max(fSpeed - 0.0125f, 0.85f)` block, `fSpeed` at 1254, comes first: `<=`, two-character operator by its columns), `pEntity->m_nModelIndex == MI_GANG_DRINK` (no inlined `GetModelIndex` there), `CVector vDiff;` then `vDiff = ...` (column 10 of line 1202) |
| `CTaskComplexGangLeader::GetRandomGangAmbientAnim` (already matching) | Rewritten to the DWARF: `GetRandomTrueFalse()`, `m_nModelIndex` (columns 41/46), `int32 randNum` locals in the `else` blocks; that made GangFollower's inlined copy agree |

`CTaskComplexProstituteSolicit::ControlSubTask` came closer (ratio 0.965 to 0.979, still 8 bytes long): the
`if (bPadQuitPressed || m_bPedsReallyNear || bInterrupted)` body starts with `m_bHavingSex = false;` before
`m_iLastTimeCarMoving = iTimeInMs;` (the columns put `m_bWaitingToStopInSecludedSpot = true` at 5208 and
`m_bNoMoreHealth = true` at 5209, the time at 5207). What's left is in the draft's first comment.

`wip/Code/Control/script12.cpp`: `dwcmp --frame` showed the original's `TempVec` at sp+0x24 and `CentreVec` with no
location; case 2332's assignment is `TempVec = CVector(NewX, NewY, NewZ)` by its columns, and case 2361 writes the
rotation into `TempVec`. The draft now does both (ours then gives `CentreVec` no location either), but the two stack
slots come out swapped and 2361's x/y store order is unchanged, so `ProcessCommands2300To2399` still differs (in two
cases now, same size).

**Learned:**

- dwcmp's "calls moved" doesn't flag two inlined setters in the other order when they're on adjacent lines;
  `tools/locals.py`'s inlined-call lines do (1220 after 1218). A register-only difference (a spill, a frame 8 bytes
  bigger) came from that order.
- A call's column three or more characters past the statement's indentation is an assignment (`pIdle = `); a
  `vmin` at an `if (` column is an `if`, not `Min`.
- The script handlers' function-scope vectors can be swapped between cases (symptom file
  `shared-function-scope-locals-swapped-between-cases.md`).
- `IsTaskValid`'s folded flag tests resisted every condition shape tried (one `||`, `else if`, nested under the
  player test with a final `return false`, a local): the fold happens whatever the source's `if` structure.

**Next:** ProstituteSolicit::ControlSubTask's 5230 store sunk with the 8000 stores (SimplifyCFG sinking; find what
keeps the original's in its block) and the 5304 halfword test; script12's stack-slot order in 2332/2361.
