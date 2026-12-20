# 2026-11-04: arm64, Coronas links (#1795)

**Done:** `Coronas.cpp` links byte-identical on arm64 and its row is gone from `config/nonmatching-arm64.csv`.
`CCoronas::RenderSunReflection` was the last function. `make` and `make ARCH=arm64` stay identical.

- The line table's `1625:11` (`Segment`'s declaration) on `sub w25, w26, #1` said LSR expanded it at the loop header,
  and `add x26` with `cmp w26` said the 16-bit index values come from a wide phi. Hand-editing the IR (`trunc i64` for
  the `+0`/`+1` values) gave ratio 0.96, then `-mllvm -available-load-scan-limit=3` gave all 427 instructions.
- The vertices are `m_3d[TempBufferVerticesStored + 0]` and `+ 1`, not `Segment * 2 + 4`.
- IndVars has to see `TempBufferVerticesStored`'s promoted load unforwarded
  (`docs/symptoms/arm64-start-unknown-to-indvars-widens-the-counter-fully.md`).

**Learned:**

- An expanded instruction's debug location shows LSR's insertion point. `-debug-only=loop-reduce,indvars` on the
  AArch64 assertions clang (via `ndk-clang` shims on `PATH`) lists the fixups and the chosen formulae.
- A `.ll` with its `uselistorder` lines dropped loses unrelated matches (`fmsub` contraction at the top here), so a
  good result from such a file can look worse than it is.

**FAKEMATCH (corrected: the original keeps the value unknown with `= 0` then `+= 4`, no extra instructions needed; see `docs/journal/2026-11-05-0228-coronas-samechannel-compound-stores.md`):** `SameChannel`, an inline helper on the loop's first `RwIm3DVertexSetRGBA`. It puts at least 3 more
instructions between the `= 4` store and the promoted load (InstCombine's scan limit is 6). The bytes prove the load
stays unforwarded, not how the original does it.

**What's left:** find the original's source for those instructions and remove `SameChannel`. Ideas not tested: a real
inline on the loop's colours or anything else LICM hoists there. Moving the two stores up isn't it (0.944 on arm64,
and armv7 misses by 4 bytes).
