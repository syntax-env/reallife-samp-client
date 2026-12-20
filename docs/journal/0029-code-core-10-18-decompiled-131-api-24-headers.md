# 2026-10-19: Code/Core (10/18) decompiled (#131); API 24 headers

**Done**

- `Code/Core/Pools.cpp`, `Profile.cpp`, `QuadTree.cpp`, `Range2D.cpp`, `Range3D.cpp` and `references.cpp` build from
  source (53 functions); with `ps2keyboard` and `PtrList` (done before) the chunk is complete, and the library is
  identical with 36 units from source. Stacked on #220.
- `tools/cc.sh` compiles with `-D__ANDROID_API__=24` (was 14): the original imports `rand`, `srand`, `atof`,
  `strtof` and `sigemptyset`, which the headers only declare as functions from API 21 on (`CRange2D` calls `rand`;
  below 21 it's an inline `lrand48` call). Every decompiled unit still matches, and libjpeg goes from 185 to 186 of
  189 (`output_message` writes to `stderr`, a symbol from API 23 on). See `docs/toolchain.md`.
- New headers: `Core/Profile.h`, `Core/QuadTree.h`, `Core/Range2D.h`, `Core/Range3D.h`, `Core/references.h`,
  `Control/Route.h`, `Task/TaskAllocator/taskallocator.h`, `Vehicles/Heli.h`, `Objects/CutsceneObject.h`,
  `Weapons/ProjectileInfo.h` (partial, with their layouts); `CPtrList()` and `~CPtrListSingleLink()` inline in
  `PtrList.h`; `CRect::DoesIntersect`'s comparisons turned round (its first test case); `GAME_OBJECT`/
  `MISSION_OBJECT`/`TEMP_OBJECT` defines in `Object.h`.

**Learned**

- An explicit cast on `memcpy`'s arguments drops their alignment (`__aeabi_memcpy` instead of `memcpy4`).
- `&aRefs[C] + 1` and `&aRefs[C + 1]` schedule a loop's increments differently.
- A member in the constructor's initializer list (`m_rect(bb)`) avoids the default constructor's dead stores; the
  line table tells which members were initialised there.
- `QuadTree`'s sector rectangles are computed from the local copy, and its point lookup returns directly from each
  branch rather than through `ChildIndex`.
- The piece for `references.cpp` has two `.text` sections (`Init` alone in an 8-aligned one); one compiled `.text`
  relinks identically, so it's how the split records an aligned start, nothing in the source.
- The original also imports `__sF` (pre-API-23 `stdio`), so something was built with older headers: **open**.

**Next**

- The remaining `Code/Core` chunks; FAKEMATCH cleanups #217 and #219; the `Events.cpp` near misses.
