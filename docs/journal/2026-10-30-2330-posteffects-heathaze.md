# 2026-10-30: PostEffects HeatHazeFX matches (statement order from the line table)

Another pass on `wip/Code/Renderer/PostEffects.cpp` (#73) with `tools/lines.py --cols` and `tools/locals.py` from
the tooling PR #795. The draft goes from 33 to 34 matching functions of 45.

Done:
- HeatHazeFX (2528 bytes) matches. The RenderWare vertex macros each have their own line, so the line table gives
  their order: in the particle loop each vertex is `u = ...; v = ...;` then SetU, SetV, SetScreenX, SetScreenY,
  SetScreenZ, SetRecipCameraZ (the draft set the screen position first, which let the int-to-float conversions be
  shared and the registers differ). Both blocks bump TempBufferVerticesStored (line 4919/4854) before
  TempBufferIndicesStored (4920/4855); the compiled stores come in the other order.
- HeatHazeFX's `bStencil` is the DWARF's constant true because it is `bool bStencil = true;` followed by
  `if (RwRasterGetDepth(RwCameraGetRaster(Scene.camera)) == 16) bStencil = false;` (line 4239, column 6): SimplifyCFG
  speculates the assignment into a select and drops its dbg.value, leaving only the initial `true`. Our object's
  DWARF now has the same `DW_AT_const_value (1)`. The mask-mode block declares debugR/G/B (255, 0, 0), as the DWARF
  lists, and the draft's unused `pVertex` (not in the DWARF) is gone.
- ImmediateModeFilterStuffInitialize: the triangle vertices set U and V before RecipCameraZ (lines 1443-1445), and
  each quad vertex has two code-less lines between ScreenZ and RecipCameraZ, drafted as U/V stores that
  DrawQuadSetDefaultUVs overwrites. The first difference moved from +0x18 to +0xf0 (the raster-size loads around
  the logf calls at the end).

Learned:
- A local the DWARF gives as a constant can still be assigned in a branch: LLVM 5 loses the dbg.value of a
  speculated assignment. Check by compiling the candidate and reading our DWARF.
- Macro-per-line code (RenderWare's vertex setters) is easy to reorder from the line table; the order changes
  register allocation and CSE of conversions even when every store is the same.

Next: the tail calls that wait on Render, Radiosity, SpeedFX and InfraredVision; Render/MobileRender's clamps;
Radiosity's draft; ImmediateModeFilterStuffInitialize's final scheduling (draft's first comment).
