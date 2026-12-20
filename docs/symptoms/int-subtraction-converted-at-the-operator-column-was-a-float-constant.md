# An integer subtraction converted at the operator's column was a float constant

Family: 4.11

**Symptom:** same bytes, an integer add or subtract of a small constant followed by a `vcvt.f32.s32` (`mvn r1, #0x7f;
uxtab r0, r1, r0; vmov s0, r0; vcvt.f32.s32`), but the original puts the conversion (and the `vmov` before it) on the
`-`/`+` operator's column, where ours has the integer arithmetic there and the conversion at the operand's opening
bracket (the implicit conversion of a parenthesised `int` takes the bracket's column).

**Try:** a float constant, `(x & 255) - 128.0f`. Instcombine turns `sitofp(x) - C` into `sitofp(x - C)` when the
integer operation can't overflow (here `x & 255` is 0..255), so the code is the same, and the new `sitofp` takes the
`fsub`'s location: the operator's column. `CRoadBlocks::CreateRoadBlockBetween2Points`'s barrier rotation (#2648,
roadblocks.cpp:942): `0.003f * ((((CGeneral::GetRandomNumber()) & 255) - 128.0f))`, the conversion at :65 (the `-`)
in the original; with an int `128` ours had it at the outer bracket. The PC 1.0 build has the same `128.0f`.
