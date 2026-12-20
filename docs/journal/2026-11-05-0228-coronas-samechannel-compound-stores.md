# 2026-11-05: Coronas, the sun reflection's first quad goes through the counters (#2018)

**Done:** `SameChannel` is gone from `CCoronas::RenderSunReflection`, with no workaround in its place. The block before
the loop now zeroes `TempBufferVerticesStored` and `TempBufferIndicesStored`, writes the first quad through them as the
loop does (`TempBufferRenderIndexList[TempBufferIndicesStored + 0] = TempBufferVerticesStored + 2`,
`m_3d[TempBufferVerticesStored + 0]`) and ends with `+= 6` and `+= 4`.

**Learned:**

- The question was the wrong one. Nothing had to stand between the `= 4` store and the promoted load: with `+= 4` the
  store's value is an `add` of a load that GVN alone resolves, so InstCombine forwards an unknown value however near
  it is. After InstCombine: `store i32 %add310, i32* @TempBufferVerticesStored`; after IndVars the wide phi starts at that
  value (a `sext`), not at 4.
- The columns said it: the first index stores are at 1738:57, the loop's at 1804:58, one tab further. The constants
  had hidden that these lines have the same text. With 3 tabs a `TempBufferRenderIndexList[0] = 2` has its `=` near
  column 33. The rows give no column between `1664` and `1738`, which is where the zeros fit.
- `=` and `+=` have the same column, so line 1763:28 and 1764:29 never contradicted the constants.

**What the evidence covers:**

- Required for the bytes on both builds: a zero stored in this function and `+=` before the loop. Zeros with the
  rest of the block as constants match too; the first block's globals with `= 6`/`= 4` don't (0.817 on arm64).
- From the columns: the index stores' left-hand side, `[TempBufferIndicesStored+0]`, without spaces in the original
  (ours 2 columns further in both blocks; clang-format adds them).
- **Unconfirmed:** the first quad's right-hand sides (`TempBufferVerticesStored + 2`) and its `m_3d[...]` indices.
  They're written as the loop's, but constants there give the same bytes and macro arguments have no columns of their
  own. Also unconfirmed: which lines the zeros stood on and their order (either order gives the same bytes).

**Ruled out on the way:** a `CamRight` computed between the stores and the loop (`CamRight` is declared, unused):
InstCombine folds its `fneg` and the window stays at 3 loads (0.812).

**Next:** `docs/symptoms/compound-store-keeps-a-known-value-from-instcombine.md` has the pattern; a long name's column
over a line of constants is worth checking in the other arm64 near-misses.
