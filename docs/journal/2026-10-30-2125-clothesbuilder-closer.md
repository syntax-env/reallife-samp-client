# 2026-10-30: ClothesBuilder.cpp, CreateSkinnedClump matches (#147)

## Done

- `wip/Code/Clothes/ClothesBuilder.cpp` from 28/37 to 29/37 matching functions: `CreateSkinnedClump` matches.
  The change flags follow the line table: with no old description `ms_ratiosHaveChanged`, `ms_geometryHasChanged`
  and `ms_textureHasChanged` are set in that order (617-619, the `if (pOldClothesDesc == NULL)` branch first);
  otherwise geometry and texture are cleared first (624/625) and a stat change sets ratios then geometry (631/632).
  `WorkOutRatios` divides `fatness` before `strength` (232/233). Each assignment's column gives the variable (the
  `=` sits one column after the name).
- `ConstructGeometryAndSkinArrays`: the three loops skip empty slots with `if (pGeometrys[i] == NULL) continue;`
  (the `if` and the body statements are at the same depth), the counts add `numVertices` before `numTriangles`, and
  the geometry is created as `*ppGeometry = RpGeometryCreate(...)` (1769) then read back into `pGeometry` (1773).
  Still not matching: the original spills `ppWeights` at the entry.

## Next

- `PreprocessClothesDesc` (block order of the rule parser), `CopyGeometry` (the `mt*` arrays kept in memory),
  `BlendTextures` (loop strength reduction) and `BlendGeometry` (register allocation): see the draft's first comment.
