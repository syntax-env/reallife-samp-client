# An add of a negative product takes the mul's column

Family: 4.11

**Symptom:** every instruction matches (a `vadd`/`fmadd` with a negative constant in the product), but the line table
puts the add at the `+`/`-` operator's own column in the original and at the product's `*` column in ours; the draft
adds a negative (`x + (-1.0f * k) * y`, or a `-y` operand).

**Try:** write a plain subtraction, `x - k * y`. Reassociate's `canonicalizeNegConstExpr` turns `x + (-C * y)` into
`x - (C * y)` and gives the new `fsub` the mul's location; instruction selection makes an add of it either way, so
only the column shows which the source had. `CAutomobile::ProcessControlInputs` (#811): the same row also fixed both
constants' names, by counting columns: `*` at 43, `-` at 63, `*` at 94 only fit
`TURN*Get2ndSteerAngle() - (1.0f-TURN)*...`, with both fractions 0.9f, not the `-1.0f * (1.0f - 0.9f)` inferred from the
folded value. arm64 shows more of these rows than armv7 (the else arm's `*`, the `ldr` of each constant): read both.

The same holds for a quotient by a negative constant (#2423, #2435). `x + a / -C` (or a step worked out as
`(float)(lo - hi) / n` and added) folds to `x - a / C`, and the `vsub` takes the division's row; `x - a / C` written
out (folded the other way, to a `vadd` of `a / -C`) keeps the operator's own row. `CShadowCamera::MakeGradientRaster`'s
loop `vsub` sits on the step's declaration line in the original, so the source adds a negative step, as the PC build
has it; `C3dMarkers::PlaceMarker`'s size `vadd` has its own row at the `-`, so the source is
`fSize - fSize * 0.3f * (25.0f - fCamRange) / (25.0f - 5.0f)`, not Android's earlier `+ ... / (5.0f - 25.0f)`.
