# PedGeometryAnalyser closer pass (#158)

## Done

- `wip/Code/Peds/PedGeometryAnalyser.cpp`: 35 → 36 of 40. `CanPedJumpObstacle(ped, entity, normal, pos)` matches:
  its end is `if (bGroundFound && fDiff < 3.0f) return true;` then the function's `return false;`. With the operands
  the other way round (`fDiff < 3.0f && bGroundFound`) it's 8 bytes longer, and `return fDiff < 3.0f && bGroundFound;`
  (the draft) computes the value instead of branching to the shared `return true`/`return false` blocks. The
  original still tests fDiff first: clang reorders the two tests, the source order only decides the block layout.

## Learned

- GetIsLineOfSightClear's `FromAdd(v1, wt)` operand order: before Reassociate, ours still reloads v1 and normals[i]
  in the branch (`-print-after-all`), because EarlyCSE doesn't look past the iSide if/else merge blocks. So the
  wt + v1 order follows from those reloads being late in Reassociate's ranking. A ternary, two separate ifs and
  declaring iSide2 next to iSide1 don't help (the first two change the code, the third gives the same).
- The original's indentation here is inconsistent (the iSide ifs' columns put them at four tabs, the f2 one at one),
  so columns give operator positions but not nesting.

## Next

- GetIsLineOfSightClear: find what lets the original's branch use the header's v1 loads before Reassociate.
- ComputeEntityBoundingBoxCornersUncached and ComputeRouteRoundEntityBoundingBox as in the draft's first comment.
