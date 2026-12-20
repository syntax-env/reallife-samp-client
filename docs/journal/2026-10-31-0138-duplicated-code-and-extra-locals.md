# 2026-10-31: duplicated-code and extra-local FAKEMATCHes: line 0, abstract-only locals, left-to-right reads

**Done:** went through the two FAKEMATCH families "duplicated or reshaped code" (#239, #252, #487, #501, #510, #533,
#609, #690, #697, #724, #732, #733) and "extra locals or early reads" (#275, #480, #484, #503, #566, #603, #631).
Fixed (no FAKEMATCH left, `make` identical, the wip drafts keep their counts):

- #480 `bacamera.cpp`: both view-matrix builders declare `scale`, `vVector`, `const RwMatrix *cameraLTM` and
  `RwMatrix *viewMatrix` in the DWARF's order; `viewMatrix` is in the DWARF, as an abstract-only local of the
  inlined builders.
- #503 `effectPipesMBR.cpp`: `openglMatFXApplyEnvMapES2` has `envMapTexture` and `envMapRaster` (abstract-only,
  lines 776 and 778), the raster read on line 784 before `GetMobileEffectSetting()`.
- #631 `EventHandler.cpp` (wip): the DWARF has a `pSeq` in the steal-car case (1327) and a `pSequence` in the last
  block (1396); comments dropped, the second renamed.
- #566 `Shadows.cpp` (wip): `StoreShadowForPole` reads the strength through `CTimeCycle::GetPoleShadowStrength()`
  twice, the second as the left operand of the expression whose right operand calls `GetMatrix()`, and declares its
  locals in a block after the test, as the DWARF has them.
- #603 `TaskGangs.cpp` (wip): `ScanForStuff`'s test is `MagnitudeSqr() < 300 && Abs(z difference) < 5` over two
  lines (the inlined calls' lines, 472 and 475); GVN merges the repeated positions and the cheap test goes first.
- #252 `RealTimeShadow.cpp`: `Update` starts with a `switch` whose two cases have the same body.
- #487 `baresour.cpp` and #510 `d3d8tex.cpp`: the duplication is the original's; the comments now say why.

**Learned:**

- Shared code at **line 0** after two branches or cases is BranchFolding's tail merge of two copies (the merged
  instructions lose their line), so the original had the code twice: `RwResourcesFreeResEntry` has `RwFree` on lines
  233 and 246 and the merged `blx` at line 0; `CRealTimeShadow::Update`'s merged `RwV3dTransformPoints` and
  `_rwD3D8FindCorrectRasterFormat`'s `orr #0x600` are at line 0 too. A call sunk by SimplifyCFG keeps one copy's
  line instead (the two `UseEntryExit` calls of #724 give one inlined copy at the second call's line), so one line
  doesn't prove one call.
- For case bodies, the copies must differ when the first SimplifyCFG runs or it merges the cases into a range or a
  masked compare; #510's `format &= ~LUM8; format |= 888;` against `format |= 888;` only become the same in
  InstCombine.
- Columns find the statement: `switch(` (no space) put #252's load at column 12; in #566 the first `*` at column 56
  is exactly `CTimeCycle::GetPoleShadowStrength()` after `ShadowStrength = ` at two tabs; in #275 `CRect::IsInside`'s
  line 136 has the loads of `left`, `right`, `bottom`, `top` at 11, 25, 40, 56 and the compares at 16, 31, 47, which
  fits `if (!(left > v.x || right < v.x || bottom > v.y || top < v.y))` (no match yet, see the issue).
- `tools/locals.py` lists an inlined function's locals as `[abstract only]` under the caller's `inlined` line: three
  of the "extra local" issues were locals the DWARF has.

**Still open** (commented on each issue): #724 (the duplicate fits the DWARF but nothing proves it), #484 (the
original's IR has one `RwEngineInstance + offset` with two users; the macro gives one per block and no source shape
tried gives one), #275, #501 (a guard clause `if (numNodes <= 0) return stream;` matches, but the lexical block at
707 says the original had `if (numNodes > 0) {`), #239, #533, #609, #690, #697, #732, #733.

**Next:** #275 from the column evidence; #501's block structure; #732 (its line table has the speed load, line 9315, at two
tabs, in a block, and the direction test, 9321, at one; the derailed path's ±0.0 comes from a constant pair).
