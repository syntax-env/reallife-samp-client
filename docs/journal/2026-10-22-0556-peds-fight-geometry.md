# 2026-10-25: Peds chunk #158: pedgen from source, PedFight and PedGeometryAnalyser to wip

**Done**
- `Code/Peds/pedgen.cpp` from source (no code survives).
- `Code/Peds/PedFight.cpp` written in full, 10 of 11 matching (`KillPedWithCar` is 8 bytes over), and
  `Code/Peds/PedGeometryAnalyser.cpp` in full, 34 of 40 matching; both wait in `wip/Code/Peds/` with what's left in
  their first comment.
- Headers: `CCollision::TestLineOfSight`, `SurfaceInfos_c::IsShallowWater`, an inline
  `CTaskComplexDestroyCarMelee::GetVehicle` (the DWARF has it inline at TaskAttack.h:1120). `make` stays identical.

**Learned**
- PedGeometryAnalyser's functions sit out of source order in the original object; defining them in source-line order
  reproduces it (clang's first-reference rule, `docs/decompiling.md`), and a tail call's `b`/`b.w` width only comes out
  right once the order does.
- The unit was split among four forked agents by source-line range, plus one for `KillPedWithCar`. Each fork had to
  carry copies of the helpers its functions inline (inlining needs the bodies in the same file), so the merge keeps
  each function from the group that owns it.

**Next**
- The leftovers in `wip/Code/Peds/` and `wip/Code/Task/`, then chunk #156 (PedAttractor; listings are ready).
