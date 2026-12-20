# PedGeometryAnalyser from source: #158 closes

## Done
- `Code/Peds/PedGeometryAnalyser.cpp` builds from `src/` (39/40, `make` identical); with `PedFight.cpp` and
  `pedgen.cpp` already there, every unit of #158 builds from source.
- `ComputeEntityBoundingBoxCornersUncached` (1548 -> 1544, matches): `pColData` initialised where the DWARF declares
  it (line 370, `GetCollisionData` inlined there) and the test written `entity.GetType() != ENTITY_TYPE_OBJECT ||
  pColData == NULL || !is_tall || (...)` (the first `||` at 376:46 has a 38-character left operand, which only the
  type test fits; LLVM still evaluates the height first); `ABS()` instead of `CMaths::Abs` (`dwcmp.py`'s extra calls,
  and a 3-letter callee in the columns); each corner one expression (`locals.py` lists the operators on lines
  521-524 and there's no row for the draft's separate updates); the four `z` stores chained on one line.
- `ComputeRouteRoundEntityBoundingBox` (4456 -> 4440, matches): `route.Clear()` first (DWARF line 762, before the
  arrays); `v = vPos1;` before `w = vPos2 - vPos1; w.Normalise();` (no line-table row after the call); the second
  loop's sides read `DotProduct(normals[i], vPosN) + ds[i]` (normals loaded before ds[i], so Reassociate's ranks
  leave the t's `Dot + ds` alone); `GetBoundSphere().m_fRadius` (no `GetBoundRadius` inline in the DWARF). FAKEMATCH:
  `iTargetCorner2` declared before `iTargetCorner1` (cleanup #943).
- `GetIsLineOfSightClear(const CPed &, ...)`: same size, in `config/nonmatching.csv` (the leads are in the file's
  first comment).

## Learned
- Reassociate canonicalises every commutative float op's operands by rank, lower rank on the LEFT; a load's rank is
  its position among its block's memory instructions (at Reassociate time, before GVN). So `ds[i] + Dot(...)` vs
  `Dot(...) + ds[i]` in an EARLIER statement (which decides the load order in the loop header) flips a later
  `-(Dot(v, n) + ds[i])` whatever its own spelling.
- Symptoms: `docs/symptoms/local-copy-after-a-call-is-reloaded.md`,
  `docs/symptoms/temporary-vectors-folded-into-each-result-line.md`.

## Next
- #943: what source order gives the original's remainder order with `iTargetCorner1` declared first.
- `GetIsLineOfSightClear`: the DWARF's constant `true` flags and the columns of the side tests (first comment).
