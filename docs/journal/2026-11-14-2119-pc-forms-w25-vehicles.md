# 2026-11-14: PC forms, wave 25 (vehicles): #2608, #2609, #2615, #2616, #2620

## Done

Checked five vehicle forms the PC 1.0 build needs against Android's binary. All five keep `make` and
`make ARCH=arm64` identical and leave `dwcmp -a --types --inlined --scopes --loclists` as it was:

- #2608 `CHeli::SearchLightCone`: `if (dotBrightness < 0.0f) dotBrightness = 0.0f;` in place of `MAX`. Same code;
  the `vmax.f32` row moves from the macro to the condition's `dotBrightness`, which is where the original has it
  (1319:7).
- #2609 `CHeli::PreRender`: the rear rotor is an if/else on `GetModelIndex() == 417`, adopted. PC's arms,
  `GetTimeStep() * w * 2.0f`, change Android's code (the original computes `w * c` and then `timestep * that`;
  there's no reassociation here), so each arm keeps the grouping, `GetTimeStep() * (w * 2.0f)`. The arms leave no
  rows, as in the original (lines 904-911). A comment there tells the PC port.
- #2615 `CBoat::PreRender` and `IsVertexAffectedByWake`: `MIN(1.0f, x)`, constant first. Same code, and the rows
  stay on the macro either way. Adopted on PC's evidence.
- #2616 `CPlane::BlowUpCar`: the flags in PC's order (bEngineOn, m_fxActive, OverrideLights, bLightsOn,
  bSirenOrAlarm, bTaxiLight). Same code. The five store rows now sit at the same constant column offset from the
  original's (2421:34, 2422:19, 2423:23, 2425:38, 2426:38); Android's old order didn't.
- #2620 `CTrain::ProcessControl`: `float WheelHeight = -...m_vecMin.z; WheelHeight += pHandling->fSuspensionLowerLimit;`.
  Same code (`-a + b` folds to the `vsub`). The `z` load, `pHandling`, `fSuspensionLowerLimit` and the `vsub` rows
  now match the original's columns (offset 6, two tabs against eight spaces); the old form was off by one and the
  `vsub` was at the `-`. The `tz +=` row (1286:24) is still unexplained: `GetMatrix().tz +=` puts it 6 columns
  earlier.

## Learned

- When the arms of an if/else get tail-merged into a select, the merged code takes the row of the condition's
  call (`GetModelIndex`), the same as a ternary's does. So rows alone can't tell the two apart. The compare's
  column relative to the start of the line is what tells (#2609).

## Next

- `CTrain::ProcessControl`'s `tz` add at 1286:24 has 6 more columns before `+=` than `GetMatrix().tz +=` does.
