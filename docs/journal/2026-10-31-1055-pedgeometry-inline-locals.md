# 2026-10-31: Code/Peds (5/9) deep dive: PedGeometryAnalyser's inline helpers get the DWARF's locals

Deep dive on the last functions of chunk #158 (`wip/Code/Peds/PedGeometryAnalyser.cpp`). Nothing new matches (36 of
40); the chunk stays open.

## Done

- `tools/dwcmp.py` reported locals that exist only in the callers' inlined copies of two helpers; both now have them,
  code unchanged: `ComputeEntityBoundingBoxSegmentPlanesUncached` declares `i` at function scope and names its
  difference `vDir` (lines 705 and 708 in the original), `CanPedTargetPoint` binds `const CVector &vPedDir` to the
  ped's forward vector before computing `vDiff`. dwcmp is clean for the unit.
- The draft's first comment records GetIsLineOfSightClear's DWARF facts the draft contradicts (below).

## Learned

- GetIsLineOfSightClear (same size; Reassociate orders six vadds differently): the DWARF has bIntersection,
  bStartIsInside and bEndIsInside as constant locals with value 1, `i` as a constant 0, and loop-body lines with gaps
  the draft's statements don't fill (1451-1502). The original's loop body is shaped differently from the draft, which
  may be what changes the operands' ranks; not reconstructed this session.
- ComputeRouteRoundEntityBoundingBox and ComputeEntityBoundingBoxCornersUncached: their locals already agree with the
  DWARF; the first differences are register choices from the prologue on (CornersUncached: ratio 0.586).

## Next

- Rebuild GetIsLineOfSightClear's loop from the line table (`tools/lines.py --cols`) with the constant flags.
