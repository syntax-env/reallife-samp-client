# A constant store is a compound one: `+=` from a zero that left no code

Family: 4.5

**Symptom:** a global gets a constant just before a loop that goes on using it, and the loop's shape needs that
constant unknown until GVN: arm64's fully widened counter (`add x26`, `cmp w26, #45`) in place of a separate 32-bit
one, with `-mllvm -available-load-scan-limit=3` giving the original's bytes. The lines around it have the global's
long name in their columns although the code only has constants: `CCoronas::RenderSunReflection`'s first index stores
are at 1738:57, the loop's at 1804:58, one tab further, where `TempBufferRenderIndexList[0] = 2` would be at column 33.

**Try:** the store as `Counter += 4` after a `Counter = 0` higher up, in a gap of the line table (`+=` and `=` have the
same column). Every read is then a load until GVN, InstCombine forwards the promoted load only the unfolded `add`,
IndVars can't know the start value, and GVN and DSE then leave the constants and no sign of the zero. Moving the store
or adding instructions before the load only hides this: the extra-instructions route needed a FAKEMATCH.
`CCoronas::RenderSunReflection`, on armv7 and arm64 (#2018). Which lines the zeros stood on and in which order is
**unconfirmed**: no rows, same bytes either way.
