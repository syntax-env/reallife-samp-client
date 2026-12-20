# 2026-10-31: Bmx and Planes deep dive (chunks #186, #189)

**Done:**
- `wip/Code/Vehicles/Bmx.cpp` 34/37 to 36/37: `ProcessBunnyHop` and `ProcessDrivingAnims` match. Only `ProcessAI`
  is left (12 bytes longer, the lean-back force).
- `ProcessAI`'s jump table: status 8 goes to the end of the switch and status 9 to the brake/handbrake body the draft
  had as `case STATUS_PLAYER_REMOTE` (a logic slip, now `STATUS_PLAYER_DISABLED`); `fLeanForce` starts at 0.0f (its
  location list starts at const 0).
- `wip/Code/Vehicles/Planes.cpp` stays 34/38; `DoPlaneGenerationAndRemoval` closer (idiff 0.88 to 0.91) with
  `CVehicle::SetMatrixForOrientation`'s statements in the original's header order (Vehicle.h lines 986-994: `xx`
  first, so `sinf` before `cosf`), and `SetGearUp`/`SetGearDown`'s wheel stores written out (the DWARF has no loop
  counter in either).
- `CPlaceable::GetRoll` and the float `CGeneral::GetRandomNumberInRange` get the locals their inlined copies have in
  the DWARF (`fRoll` in an `if (m_pMat)` block, `num`); no code change in the drafts checked.

**Learned:**
- The line table's columns settled both Bmx near-misses: `ProcessBunnyHop`'s `||` at column 28 only fits
  `m_fControlJump > 0.0f || bPerformJump` (the machine code tests `bPerformJump` first), and `ProcessDrivingAnims`'s
  compare at column 48 puts `fPedalSpeed < fSprintSpeedMax` second. Both changed block layout, not the tests' order.
- `ProcessDrivingAnims`'s closing pedal-angle stores are line 0 with only the load at a line: the statements end both
  branches of `if (pAnimHop)` (docs/symptoms/check-repeated-in-both-branches-has-no-line.md).
- `ProcessAI`'s lean-back force: in the original the two branches of the model-468 test join at the `fadd` (each
  keeps its `fmul` by 0.7/0.5, the constant 0.3/0.5 is a phi copy, the add is line 0). Ours sinks both `fmul`s
  and `fadd`s in the pre-inline SimplifyCFG and makes selects. Reading the member in one branch and `GetGasPedal()` in
  the other reproduces the original's IR up to the post-inline SimplifyCFG, which then sinks the gas load (through an
  address select) and the `fmul`. Something keeps the original's two `fmul`s from being sunk or speculated; not found.
- `PreRender`'s landing-gear phi copies: `tools/m2rorder.py` gives the join's phi order (fSecondRetractAngleR ...
  nMainGearAxis), but the copies in cases 553 and 592 are ordered in ways no single phi order explains.
- `CColPoint::GetNormal()` and `CColModel::GetBoundBox()` not being listed as inlined in `PreRender` proves nothing:
  getters returning references leave no instructions, and the members are private.

**Next:** `ProcessAI`'s lean-back (look at what the original's line-221/223 columns say about the expression's shape,
and at the brake test's columns, 218:33/57/60, which don't fit the draft's spelling); Planes'
`ProcessFlyingCarStuff`/`PreRender` (same size) and `ProcessControlInputs`/`DoPlaneGenerationAndRemoval`.
