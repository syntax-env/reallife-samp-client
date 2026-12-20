# 2026-10-31: LoadCollisionFile's NULL pColModel; LSR and if-converter traces (FileLoader, ClothesBuilder)

A pass over chunks #137 (`wip/Code/Core/FileLoader_overlay.cpp`) and #147 (`wip/Code/Clothes/ClothesBuilder.cpp`)
with the assertions-enabled build of the original compiler (`-debug-only=...`).

## Done

- **`CFileLoader::LoadCollisionFile` matches** (364 → 360 bytes; the unit's draft goes from 45 to 46 matching
  functions). The original sets the pointer it passes to the loaders to 0 after `SetColModel` (`mov.w r11, #0`), and
  its DWARF has `HasColModel` inlined but no `GetColModel`. The outer `pColModel` is initialised to NULL and only the
  path that already has a model assigns it (`else pColModel = &pModel->GetColModel();`); the `new CColModel` goes
  into the inner, shadowing `pColModel`, so the outer one stays NULL there (the original then calls the loaders with
  `*NULL` and stores the level at address 0x28: a bug, on a path the shipped data presumably never takes). The
  `pModel` and `DoesItOwnTheColModel` tests are nested ifs, as the line table has them (3120:6 and 3123:7, the body
  at four tabs); the `&&` form gives the same bytes. Symptom file:
  `docs/symptoms/zero-materialised-after-a-call-is-a-null-initialised-local.md`.
- ClothesBuilder.cpp: nothing matched (still 29/37); what the traces showed is below.

## Learned

- **`BlendTextures` (all three) is Loop Strength Reduction's search-space narrowing.** The original addresses each
  pixel as `base + i*4` recomputed in the loop (`ldrb [base, i, lsl #2]` for red, `add rX, base, i, lsl #2` then
  `[rX, #1]`, `[rX, #2]`, the alpha store at `[rX, #3]`): LSR's formulae `reg(base) + 4*reg({0,+,1}) (+ unfolded
  imm)`, one induction variable. `-debug-only=loop-reduce` on ours (5-argument version): 8 uses with 8-10 formulae
  each (product ~1.7M, over the 65535 limit), so "The search space is too complex"; the superset pass removes
  nothing, then "uses separated by a constant offset will use the same registers" merges the red use into the
  alpha store's (`{3 + pDest,+,4}`, fixup offset -3) and the source red into source blue's; each merge deletes the
  scaled formulae from the receiving use (ARM has no `reg + reg<<2 + imm`), so the solver ends with three
  pointer-like induction variables (`{1 + pDest,+,4}`, `{2 + pSrc,+,4}`, i). The original's solution (registers i,
  pDest, pSrc; addrec cost 1) costs less than ours (addrec cost 3) and would win if its formulae survived, so the
  original's LSR saw a different use list or order. Source variants (RwRGBA casts, `(p + i*4)[k]`, `*(p + i*4 +
  k)`, `4*i`, `i << 2`, `(uint32)i`, `k + i*4`) and every use-list order of the shared `i*4` (IR surgery with
  `-emit-llvm-uselists`) gave 250, 254 or 262 bytes, never the original. `-mllvm -disable-lsr` gives 272 (the `or`
  indexes then stay `orr`, not the original's `add` + immediate). The DWARF's `pSrcPixels2`/`pDestPixels2` sit in
  the same registers as `pSrcPixels`/`pDestPixels` for the whole function (plain copies). The loop body's loads
  are all at column 23 (destination) or 22 (source) whatever the channel, and the `for` line is written without
  spaces (`for(i=0; i<RwRasterGetWidth(pSrcRaster)*RwRasterGetHeight(pSrcRaster); i++)`, from 2226:13, :41, :74),
  so the channel assignments look aligned (`destColour.red   = ...`); the blend lines put the cast's parenthesis at
  column 28, i.e. three tabs and `(uint8)(...)` (unconfirmed).
- **`CObjectData::Initialise`'s search loop is the same LSR narrowing**: 25 uses, too complex, ours keeps
  `{ms_aObjectInfo + 80,+,80}` (offsets 0, then -76..-4 after the increment), the original a register 40 bytes lower
  (offsets +40, then -36..+36,
  smaller immediates).
- **`CClothesBuilder::ConstructGeometryAndSkinArrays`** (same size): `-debug-only=regalloc` shows ppWeights' interval
  (`%vreg84`, hint r2) evicted three times, then region-split for r8 with "spill on entry" of the block that calls
  `RpGeometryCreate` (BB#6); the original spills it in the entry block, before the `numModels == 0` branch.
- **If-conversion in LoadObjectTypes/ReloadPaths** (`-debug-only=ifcvt`; the pass is `if-converter`, which
  `-print-before` can't name for ARM, so take the dump after "ARM Execution Dependency Fix"): in LoadObjectTypes
  ours converts the "end" test's second and third terms (`Ifcvt (Triangle false): BB#51 (T:54,F:52)`) where the
  original converts the first two; the token order is by `NumDups`, kind, then block number, so the first-term
  head's token presumably didn't exist (unconfirmed which check failed: the trace only prints successes). In
  ReloadPaths the `'\0'`/`'#'` test isn't converted at all: before the if-converter ours has two one-instruction copy
  blocks (`mov r5, r9`, pathNode's phi, one per critical edge from each test into the latch) where the original's two
  branches reach the same block.
- `ClothesBuilder::CopyGeometry`'s vertex loop in the original reloads the `mt*` pointers from their stack arrays
  after two stores (x and y through registers, z through `ldrd r1, r2, [sp, #36]`), which suggests the arrays stay in
  memory and may be clobbered by the float stores (unconfirmed: their address would have to escape somewhere).

## Next

- BlendTextures/CObjectData::Initialise: find what makes the original's LSR keep the scaled (or centred) formulae;
  candidates are a different number of uses (e.g. one access fewer, or loads and stores through different pointer
  values) or a different use order; compare `-debug-only=loop-reduce` traces of variants against the original's
  solution rather than the bytes.
- ReloadPaths: find a source shape that leaves one copy block for both `continue` edges (or none).
- Chunk #147 had no matching improvement this time; the claim can be released.
