# 2026-11-03: OctTree.cpp reads as an octree colour quantiser (#1616)

**Done**

- Comments added on what the code reuses:
  - while the palette is filled, `ms_level` is the next free entry, and a leaf's `cc` becomes its entry's index
    (which `FindNearestColour` returns)
  - `red`/`green`/`blue` are sums over `cc` colours
  - each level of `InsertTree` takes the next bit of r, g and b as the child index
  - `ReduceBranches` merges nodes until the colours fit
  - `includeAlpha` keeps entry 0 as the transparent colour
- `ReduceTree`'s empty `if (branches < 2) {}` stays. The line table backs it (lines 169-176 leave no code), and
  `branches >= 2` compiles differently.
- Checks: `make` is identical, and the format check passes.

**Learned**

- `FillPalette`'s `*(pPalette + ms_level * 4 + n)` has to stay. As `pPalette[ms_level * 4 + n]`, both
  `COctTree::FillPalette` and `COctTreeBase::FillPalette` (which inlines it) stop matching, so the pointer sums are
  the original's spelling. A comment there says so.
