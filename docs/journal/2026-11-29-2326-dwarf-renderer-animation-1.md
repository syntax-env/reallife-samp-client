# 2026-11-29: DWARF pass over six Renderer and Animation units

**Done.** I fixed locals, scopes, location lists and inlined calls against the original's DWARF in `Sprite`,
`PostEffects`, `clouds`, `fluff`, `AnimBlendHierarchy` and `AnimBlendNode`. The bytes are unchanged on both
architectures.

**Learned.**
- `fAlpha = 0.0f` at the declaration, then `if (dt != 0) fAlpha = ...;`, gives an `=0` range the original lacks
  (`CAnimBlendNode::Update` and the three like it). An `if`/`else` with `fAlpha = 0.0f` in the `else` gives the
  original's single register range, with the same bytes.
- `x |= F();` and `if (F()) x = true;` have the same bytes in `CAnimBlendHierarchy::MoveMemory`, but the columns
  decide it: the original's `orrs` and the call are 20 columns apart, the length of `GetAnimSequence(i)->`, so the
  `if` form is right. Its `bMoved` gets the `=0 =1` list too.
- `CClouds::RenderSkyPolys`'s fourth corner is `-Forward + Right + ...`: the original's line has three `operator+`
  and no `operator-`. Its `operator-` (unary) left no instructions because it was CSE'd with the line before, so
  `tools/locals.py` doesn't list it.
- `CPostEffects::InfraredVisionStoreAndSetLightsForHeatObjects` starts with an early return
  (`if (!m_bInfraredVision || m_bInCutscene) return;`). The columns of `||` and `m_bInCutscene` show it.
- The `RpAnimBlendClumpGetAssociation` family's `pList` begins as `[r0+0]`, a salvaged load. So the original's
  loop reads `pAnimBlendClump->m_list.pNext` and `pList->pNext` as two loads that InstCombine folds into one, and its
  line-0 load row agrees. But the `for (pList = ...m_list.pNext; pList; pList = pList->pNext)` and `while (pList)`
  forms both rotate the loop and add 6 instructions, so `RpAnimBlendClump` is left as it was.

**Unconfirmed.** `CPostEffects::Fog` and `InfraredVision` need a bare `{ }` around most of their body to get the
original's lexical block. Whatever opened that block in the original (a macro, an `if` that folded away) isn't in
the DWARF. `UnderWaterRipple` sets `strength = 255;` first because its location list holds 255 from the first
instruction on, and nothing in the code reads it.
