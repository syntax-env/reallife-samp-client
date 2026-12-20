# arm64: `extr` where ours has `bfxil` shows a shift pair

Family: 4.7

**Symptom:** sign bits gathered into a mask (`((p[0] >> 30) & 2) | ... | (p[3] >> 31) | ...`) match on armv7, but on
arm64 the original joins one term with the `>> 31` term by `lsr w8, w8, #31; extr w8, w8, w9, #31` where ours has
`lsr #30; and #2; bfxil`. The line table's columns give it away: each of the original's terms has its `and` at a
column before its `lsr` (ours: the `>>` first, the `&` after).

**Try:** write each term as a shift pair, `((p[0] >> 31) << 1)` (`* 2` gives the same code). The IR keeps `shl (lshr
x, 31), 1`; instruction selection turns it into `lsr #30; and #2` (the `and` at the first operator's column, the
`lsr` at the second's) except where it is or'ed with the `>> 31` term, which becomes `extr`. `CCollision::
TestLineBox_DW` (Collision.cpp 2213/2214; found in wave 10, #1807, not applied there as the issue was held: every
term of `s` and `e` in this form matches, 672/672 bytes).
