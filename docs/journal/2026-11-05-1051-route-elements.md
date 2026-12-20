# 2026-11-05: the route classes' MAX_NUM_ROUTE_ELEMENTS (#319)

**Done**

- `Route.h`: CPointRoute, CPatrolRoute and CNodeRoute each get the DWARF's anonymous class enum
  `MAX_NUM_ROUTE_ELEMENTS = 8` (Route.h lines 34, 211 and 384 in the DWARF, inside each class). Their arrays
  (`m_routePoints`, CPatrolRoute's `m_anims`) and the size tests in their inline bodies (`< 8`, `>= 8`, `iSize <= 8`)
  use it.
- Checks: `make` is identical, the format check passes, Route.cpp compiles for arm64.

**Learned**

- Found in the list of DWARF enums with no enumerator in `src/`. Its three copies are class-scoped, so each class
  needs its own.

**Next**

- TaskSeekEntity.cpp's `m_PointRoute->GetSize() < 8` is `CPointRoute::MAX_NUM_ROUTE_ELEMENTS` (if the enum is made
  public there), under that unit's chunk.
