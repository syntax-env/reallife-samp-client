# 2026-11-01: TaskJumpFall builds from src/ (#175)

## Done

- `CTaskSimpleJetPack::ProcessThrust` matches: the fChange clamps test `pPed->GetWasStanding()` (a getter call keeps
  the `||`'s polarity through the first InstCombine, giving `it ne; vmovne`), `vecPreThrustSpeed =
  pPed->GetMoveSpeed()`, line 4024 `(pPed->GetMoveSpeed() - m_vecOldSpeed) + (pPed->GetMoveSpeed() -
  vecPreThrustSpeed)` (m_vecOldSpeed at column 50, as the line table says), `m_vecOldSpeed = pPed->GetMoveSpeed()`,
  and `float fThrustLimit = 1.0f;` then an if (its location list starts at the constant).
- `CTaskSimpleClimb::ProcessPed` matches: `else if (m_pClimbEnt && m_pClimbEnt->GetIsTypeVehicle())` (2498) keeps the
  original's reload of the type byte.
- `CTaskSimpleClimb::ScanToGrabSectorList` reaches the original's 2000 bytes with switches at 3289, 3294, 3299 and
  3363 (columns 7/8 are `switch` keywords) but is far from matching (ratio 0.83); it is taken from the original
  (`config/nonmatching.csv`), with one condition spelled for size marked FAKEMATCH (cleanup #1153).
- The unit moved to `src/` and `make` is identical. On the way: function order follows the DWARF's lines
  (CTaskSimpleJump's StartLaunchAnim and Launch after HasPedHitHead, CTaskSimpleClimb's DeleteAnimClimbCB through
  TestForClimb after StartAnim, CTaskSimpleJetPack::DropJetPack before ProcessControlAI);
  `CTaskComplexFallAndStayDown::CreateNextSubTask` calls `CreateSubTask(TASK_FINISHED)` (inlined to NULL; the call
  puts CreateSubTask before CreateFirstSubTask in .text); `ms_fMinForStretchGrab` is defined after the climb offsets
  (the DWARF's order), so `.data.rel.ro` is created first (`$d` order).
- Logic fix found through `.rel.dyn`: Climb::ProcessPed's offsets switch was wrong. The original's pointer tables say
  grab and pull-up use the hanging offsets, stand-up and vault the at-edge ones, finished and finished-vault the
  stand-up and vault offsets.

## Learned

- Four new symptom files: a bitfield read vs its getter in an `||` clamp, a redundant null test keeping a reload, a
  getter in a copy deciding which GEP survives, and a switch's pointer lookup table revealing the case mapping.
- A switch's dispatch carries the `switch` keyword's line and column (calibrated on Climb::ProcessPed's 2533:3), which
  is how ScanToGrabSectorList's piece tests were placed.
- ScanToGrabSectorList's gotos out of switches create a cleanup-destination dispatch (`movs r0, #5` and a compare of
  it) the original doesn't have; its structure is probably goto-free.

## Next

- #1153: ScanToGrabSectorList's real structure.
