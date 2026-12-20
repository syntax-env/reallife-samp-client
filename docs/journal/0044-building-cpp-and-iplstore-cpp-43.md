# 2026-10-19: Building.cpp and IplStore.cpp (#43)

**Done**

- `Code/Buildings/Building.cpp` (20 functions with the vtables' inline copies) and `IplStore.cpp` (33) build from
  source; the library is identical with 90 units from source. gta-reversed's `IplStore.cpp` gave the logic, with
  differences:
  - `SetIplsRequired` passes `SetIfInteriorIplIsRequired` for high interiors and `SetIfIplIsRequired` for the current
    area (the other way round in gta-reversed).
  - `LoadIpls` only takes mission vehicles that are SIMPLE, PHYSICS or ABANDONED.
  - `LoadIplBoundingBox` only records entities that have a LOD in `ppEntityArrayToUpdate`.
- Header fixes:
  - `CRect::IsInvalid` is `left > right || bottom > top`, and `CRect::DoesIntersect(v, r)` is
    `v.x >= left - r && ...`. Their compare forms come from the code; no other decompiled unit uses them.
  - `CEntity` befriends `CIplStore`, which reads `m_iplIndex` directly.
  - The streaming flags (`STREAMING_GAME_REQUIRED` and so on) and the cleanup types (`CLEANUP_CAR`, `CLEANUP_CHAR`)
    are defines with values from the code.
- New partial headers: `Buildings/IplStore.h`, `Core/FileLoader.h`, `Collision/ColAccel.h`, `Vehicles/cargen.h`,
  `Objects/DummyObject.h`; `CMissionCleanup::GetMissionEntities`, `CMenuManager::MessageScreen`.

**Learned**

- Five symptom rows. Two are worth repeating here:
  - The null path of an inlined `CPool::New()` survives or not depending on the statement order after it.
  - `bb += call()` and a local copy compile differently.

**Next**

- More unit chunks.
