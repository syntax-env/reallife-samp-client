# arm64: `extr` instead of `lsr`/`and`/`bfxil` is a sign-bit shift pair

Family: 4.7

**Symptom:** arm64 only: `(x >> 30) & 2 | (y >> 31)` gives `lsr`, `and`, `bfxil` where the original has `lsr w8, w8,
#31` and `extr w8, w8, w17, #31`, one instruction shorter. The neighbouring terms of the same line are `lsr` and `and`
in both builds. In the line table the original's `and` has the *lower* column and its `lsr` the higher, the wrong way
round for `(x >> 30) & 2`, and the single `lsr #31` sits at the column the `and`s have on the line above.

**Try:** the two columns are `>>` and `<<`, five apart in `>>31)<<`: write `((x >> 31) << 1)`. The pairs stay `shl` of
`lshr` in the optimised IR; instruction selection joins most of them into `lsr`/`and`, with the columns the other way
round, so those terms' code doesn't change. The pair `or`ed with a plain `y >> 31` becomes `extr` instead
(`tryCombineToEXTR`; that it comes first is read from the result, **unconfirmed** by a trace).
`CCollision::TestLineBox_DW` (#1807): all twelve sign bits, `((p[0] >> 31) << 1) | ((p[1] >> 31) << 3) | ...`. It also
put the `fsub`s before it in the original's order.
