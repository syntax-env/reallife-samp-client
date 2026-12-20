# 2026-10-31: Shadows.cpp deep dive (#75), 34 to 36 of 39

**Done:** in `wip/Code/Renderer/Shadows.cpp`, `StoreStaticShadow` and `CastShadowEntityXYZ` match, `StoreShadowForVehicle`
is now the same size (register allocation left). What fixed each function:

| Function | Fix |
|---|---|
| `StoreStaticShadow` (784 to 780, match) | The body sits in `if (DistSqr < MaxDist * MaxDist \|\| MaxDist == 0.0f) { ... } return true;`: the early returns, the "slot not found" return and the final `pFirstBunch` test all reach that one `return true` block, which the original shares (ours had an early-return block and a select at the end, `bool-function-shared-return-true-block.md`). The search loops are `while (ShadowNum < 48 && ...) { ShadowNum++; }` (the increment on lines 414 and 455, one tab deeper than the loop at 412/453), the fill is unconditional after `if (ShadowNum == 48) return true;` in the else, `Int16 ShadowNum = 0` (DWARF line 381) and `float DistSqr, Dist, ShadowStrength` declared first, and the update path stores `UpdatedThisFrame` (line 428) before `Type` (430) |
| `CastShadowEntityXYZ` (1796 to 1800, match) | The inlined callback's locals from the DWARF: `RwV3d collVerts[3]`, then after the back-face test `RwV3d vShad[3]`, `CVector adj = *collNormal * -0.028f`, `RwV3d newVerts[3]`, with the three sums as `RwV3dAdd(&newVerts[i], &collVerts[i], &adj)` (lines 3290-3292 have one column each: a macro). The colour code as the DWARF's blocks say: `RwReal fadeVal = ...; RwUInt8 val = (fadeVal < 0.0f) ? 0 : ...` in the fade branch, `RwUInt8 val = param->shadowValue;` in the other; that keeps the non-fade branch's three stores |
| `StoreShadowForVehicle` (1968 to 1964) | The DWARF's two lexical blocks are `if(CTimeCycle::GetShadowStrength())` (line 638, column 5) and `if(DistSqr < fMAX_SHADOW_DISTANCE * fMAX_SHADOW_DISTANCE)` (707, column 6) around the rest, `bool bDrawShadow = false;` (const 0) is declared, the second switch's cases are in line order (bike 816, heli 841, planes 849, RC baron 857, car 865), and the planes set the texture (849) before `ShadowStrength` (850). The size came from the car case moving last. Left: the original spills pShadowTexture's phi at each case (`str [sp, #0x34]`) while ours keeps it in fp |
| `RenderStoredShadows` (1656 to 1680) | The raster is `RwTextureGetRaster(asShadowsStored[ShadowNum].pTex)`: the original reloads pTex from the array after `SetRenderModeForShadowType` (`ldr r0, [sl]`), so it isn't the `tex` local. The size went up (register copies on the `isAdditive` chain's join); the register allocation was already different |

**Learned:**

- A `bool` function whose `return true`s all branch to one block was written with an enclosing `if` and a final
  `return true`, not with early returns: SimplifyCFG turns a trailing `if (x) return true; return false;` into a select
  when the early returns have their own block.
- `RwV3dAdd` (and the other `RwV3d` macros) show as one column per line in the line table. A RenderWare-style
  callback (`ProjectionParam`, `ZCLIP`, `RwIm3DVertexSetRGBA`) uses the macros, even inlined into game code.
- A `switch`'s case order changes which case gets the phi's incoming value without a reload: `StoreShadowForVehicle`'s
  car case first kept a copy of the initial texture.

**Next:** `CastShadowEntityXY` (5548 against 5776) is the big one. `StoreShadowForVehicle` and `RenderStoredShadows`
are register allocation: IR surgery with branch weights, or the brief's `-print-after-all`, to find what spills the
original's phi.
