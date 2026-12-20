# 2026-11-29: DWARF pass over Collision (Collision, ColSphere, CollisionPlugin, ColModel, ColAccel)

**Done**
- dwcmp `--types --scopes --loclists`: `Collision.cpp` 25 -> 17, `ColSphere.cpp` 3 -> 0, `ColModel.cpp` 2 -> 0,
  `ColAccel.cpp` 2 -> 1, `CollisionPlugin.cpp` 1 -> 1 (its missing locals are in; one location left).
- `bCollided |= F(...)` written `if (F(...)) bCollided = true;` in the camera-collision functions: the
  original's `=0 =1` (and `CheckCameraCollisionObjects`' `const=1`), same bytes.
- `DistToLine`/`DistToLineSqr`'s names and `fDistanceAlongLine * fDistanceAlongLine` (no `CMaths::Sqr`),
  `PointInPoly`'s `bool b[3]` and `principleAxis`, `pNextLink`, `pOldLink`, `pEntity->GetBoundRadius()`,
  `GetBoundingBoxFromTwoSpheres`' declaration order, `CColSphere`'s `vDiff`/`d2`/`r2`/`bFlag` and
  `IntersectEdge`'s `else` block, `CPools::GetColModelPool()`, `cacheIPLSection` without the `item` reference.
- `CollisionPlugin.cpp`: the stream reader's parameter names, `pBuffer`, `pColTag` and the file's own `ColTag`
  (tag, size, name: 0x20 bytes, as the DWARF has it).
- Bytes identical on armv7 and arm64; the rows improve or stay in every changed function.

**Left**
- `ClumpCollisionStreamRead`'s `iCollType` (original `=2 =3 =0`): a collision version the tag switch sets, but
  the rows put every compare on the switch's line; an `int32 iCollType = *(int32 *)pBuffer` made the rows worse,
  so it stays declared and unused.
- `order:` in `TestLineTriangle`, `ProcessLineTriangle`, `ProcessVerticalLineTriangle`,
  `IsStoredPolyStillValidVerticalLine`, `TestLineBox_DW` (one-line declarations listed by first assignment),
  `SphereVsEntity`'s block around the triangle part (a bare block changes the bytes), the `CPtrNode::GetNextPtr`
  calls the original makes at the end of the loops, the `CMaths::Sqr`/`operator*` calls in the sphere tests.
- `ColAccel::addIPLEntity`'s `add` location.
