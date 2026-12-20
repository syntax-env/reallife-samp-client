# PC forms, wave 23: carctrl.cpp's link-direction macro and signed wobble, FightHitCar, AddTrace

## Done

Checked four of the PC repository's issues against Android's binary. All four forms are adopted: both builds stay
byte-identical, `dwcmp -a --types --inlined --scopes` and `cuenums.py` are unchanged (apart from carctrl.cpp's line
numbers moving), and the line rows get closer to the original's.

- **#2568** `CTaskSimpleFight::FightHitCar`: `pHitCar->VehicleDamage(.00075f * pHitCar->pHandling->fMass *
  fStrikeDamage, ...)` and the same with `.01f`, without PC's bracket round the mass. Our columns (40, 51, 62, 68 and
  37, 48, 59, 65) are now the original's (34, 45, 56, 62 and 31, 42, 53, 59) plus our 6 columns more of indent. Before
  the change they were in another order.
- **#2574** `CCarCtrl::UpdateCarOnRails`: the y wobbles shift a signed sum, `(((Int32)(Seed + Link.GetIndex()) >> 3) &
  7)`. ARM's `ubfx` is the same for either sign, so the evidence is the PC exe's `sar`. The text is the same length,
  so the rows didn't change (the `ubfx` at 97 and the `- 3` at 102 on both sides).
- **#2575** `CBulletTraces::AddTrace`: `fVolumeScalingFactorDB = 20.0f * CMaths::Log10(...)`. The constant's `vmov`
  and the `vmul` now sit at 56, the original's 38 plus our 18 columns more of indent. Before the change they were at
  92.
- **#2577** carctrl.cpp: `#define DIRB_TO_FLT(d) ((d) * 0.01f)` at all 70 sites, with the Invert factor after it.
  The name is ours (11 characters, the length the columns give). The PC repository uses the placeholder
  `UNK_MACRO_422760`. In every function with rows for these lines, the original puts each DirXb/DirYb `ldrsb` on the
  same line:column as the `vmov`/`vcvt` that follows it: GenerateOneRandomCar, UpdateCarOnRails,
  PickNextNodeRandomly, PickNextNodeForPlayer, PickNextNodeToFollowPath, SteerAICarWithPhysicsFollowPath,
  SteerPlayerWhilstCruising, DealWithBend_Racing and ClipTargetOrientationToLink. Ours didn't before the change and
  does now in all of them. In UpdateCarOnRails the four lines also have the original's row counts, and the outer
  `*` is 74 columns after the macro, as in the original (87 - 13). PickNextNodeToChaseCar's and
  SteerAICarWithPhysicsFollowPath_Racing's copies are dead and have no rows. They use the macro too, for consistency.

## Learned

- A product's operand order and an unbracketed `a * b * c` against `a * (b * c)` don't change the bytes here, but
  the columns show them. Before choosing between equal forms, check `lines.py --cols` against the original's columns
  (correct for the indent).

## Next

- autopilot.cpp (`CAutoPilot`) has the same `pOldLink->DirXb * 0.01f * InvertDirOldLink` products, and its rows look
  like the macro too (`ldrsb` of DirXb at 51:12, the statement's first column). That would need the macro in a shared
  header (pathfind.h), or a copy in autopilot.cpp. Not checked further: it's outside #2577.
- trafficlights.cpp's `(pLink->DirXb * 0.01f)` is the same question.
