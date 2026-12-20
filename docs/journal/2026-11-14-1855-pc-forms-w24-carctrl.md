# PC forms, wave 24: GenerateOneRandomCar's on-screen Dist test (#2597)

## Done

- **#2597 `CCarCtrl::GenerateOneRandomCar`**: adopted PC's `Dist > (CMaths::Max(170.0f, (float)pNewVehicle->
  ExtendedRemovalRange) * TheCamera.GenerationDistMultiplier) ||`, with the first disjunct on one line (in a
  `// clang-format off` block: it's 137 columns long at that depth). Both builds identical, `dwcmp -a --types
  --inlined --scopes` unchanged. Ours had the multiply and the `GenerationDistMultiplier` load on two lines (1228:91,
  1229:50) and the compare at 1229:75; now all on one line with the original's spacing: `*` +0, the load +12, the
  compare (`||`) +38, as the original's 1606:85, :97, :123.

## Learned

- The `(float)` cast on the `Int16` `ExtendedRemovalRange` leaves no trace on Android: its `vcvt.f32.s32` sits in a
  line-0 row (`Maths/Vector.h:0`, scheduled into `Magnitude2D`), and clang 5 emits no `DW_AT_call_column`, so the
  inlined `CMaths::Max`'s column can't place it. Its evidence is the issue's indentation reading (rows 1559 and
  1561) and the PC binary.

## Decided

- PC's form adopted whole (bracket and cast): same bytes and DWARF, columns now fit.

## Next

- Nothing left on #2597.
