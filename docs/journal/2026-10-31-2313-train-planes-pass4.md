# 2026-10-31: train.cpp matches; Planes 35/38 (chunks #191, #189)

**Done:**
- `CTrain::ProcessControl` rewritten from the DWARF, the line table and the code (5616 bytes and idiff 0.498 to a
  match), then `FindPositionOnTrackFromCoors` (`m_nTrainFlags.bDirection == bDir` operand order) and
  `SetNewTrainPosition` (its tail calls' offsets) followed: `src/Code/Vehicles/train.cpp`, all 53 functions, `make`
  identical (closes #191).
- `wip/Code/Vehicles/Planes.cpp` 34/38 to 35/38: `ProcessControlInputs`' yaw smoothing.
- Logic fixes in ProcessControl (goal 2): the player's "stopped" threshold is `ABS(LinearSpeed) < 0.001f` (not
  0.01), the drag factor `Pow(0.99975f, ...)`, the derail path doesn't return (it runs `CPhysical::ProcessControl()`
  and carries on), the curve check's previous nodes wrap to `NumTrackNodes_T` (not `- 1`), the forced slow-down
  keeps `Gas` with `CMaths::Min(0.0f, Gas)`/`Max` by the dot product with `GetForward()`, the passenger modes are
  sequential `if`s (mode 0 falls into mode 1 the same frame) inside the non-engine branch, a node change raises the
  audio event in both branches, the derailed (static-frames) path's limits are set by one `GetStatus()` test and the
  buoyancy mass factor is `-0.008f` with `1.0f + 0.05f * fBuoyancyFraction`, `m_fTrueDistanceTravelled` is
  `(OldPosition - GetPosition()).Magnitude()` and the front point adds `m_vecMoveSpeed * CTimer::GetTimeStep()` with
  `+=`. Rear/front coordinates read `pTrackNodes_T[NextNode].GetCoorsX() * Inter + pTrackNodes_T[CurrentNode]...
  * (1.0f - Inter)` (columns 47/55/96/104, the front's shifted by "Front" and "TempCurrentNode").

**Learned:**
- Columns located statements: `if(` (no space) is common in this file, case labels are indented inside the switch,
  and long `pTrackNodes_T[...].GetLengthFromStart()` expressions fitted columns 64/79 exactly. The passenger block's
  depth put it in the else branch (`docs/symptoms/test-skipped-on-one-path-is-inside-the-other-branch.md`).
- `-debug-only=stackcoloring`: the original's slots need TempUp's alloca before TempFront's
  (`CVector TempUp, TempFront, TempRight, OldPosition;`; the DWARF's listing doesn't order same-line declarations,
  see `stack-slots-shared-by-same-line-declaration-order.md`).
- `-debug-only=regalloc` showed the register swap came from a long `CurrentDist` live range: the original reassigns it
  before the front loop (`value-reassigned-before-a-second-loop-shortens-a-live-range.md`).
- The last block (lighting) was GVN load PRE through the inlined `GetLightingFromCollision`, which returns from
  inside its hit branch and has a `bool ReturnValue` from `ProcessVerticalLine` (`DW_AT_const_value` 0)
  (`inlined-helper-returning-inside-its-branch-lets-gvn-pre-a-load.md`). The out-of-line copy matched either way.
- `fTurnSpeedLimit = 0.003f * 0.3f` (one ulp above 0.0009f), as `CAutomobile::ProcessControl` has it.
- The passenger test needed `m_nModelIndex == 570` before `!bMissionTrain` to keep the bit test apart from the
  `0xb` mask (cf. `bitfield-tests-merged-across-and-chain.md`).
- Moving train.cpp to `src/` swapped two `$d` symbols: `aStationCoors` is the first global the DWARF lists for the
  unit, so it's defined at the top (its `.data` before the vtable's `.data.rel.ro`).
- Planes' yaw: `lerp-operand-order-decides-what-simplifycfg-hoists.md`.
- `DoPlaneGenerationAndRemoval`'s extra tail merge happens in MachineBlockPlacement's post-placement tail merge (the
  final layout already equals the original's) (**corrected** 2026-11-01: it was the first Control Flow Optimizer run,
  fixed by inverting case 1's `HasModelLoaded` test; see `2026-11-01-0109-planes-closes-189.md`); restructuring the LaRiots/weather tests as sibling ifs (columns 11 on
  lines 2057/2067) and the case-0 condition as an `&&` chain didn't change it.

**Next:** Planes: `DoPlaneGenerationAndRemoval` (find why the first placement differs: `-debug-only=block-placement`
on the chains around the exit), `ProcessFlyingCarStuff` (the hoisted `ms_fTimeStep`/`g_fx` address spills),
`PreRender` (phi copy order in the gear switch).
