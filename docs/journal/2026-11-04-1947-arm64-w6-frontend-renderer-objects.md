# 2026-11-04: arm64 wave 6, FrontEnd, MemoryHeap, Pipes and Objects leftovers (#1783, #1786, #1789, #1845, #1870)

**Done** (armv7 `make` identical, `make ARCH=arm64` identical)
- `Radar.o` links on arm64 from source (its row dropped from `config/nonmatching-arm64.csv`). Functions matching on
  arm64 in the units worked: Radar 69 -> 70/70, MemoryHeap 25 -> 29/30, Object 52 -> 54/57, Frontend 39 -> 40/45
  (`funcdiff.py`). armv7 unchanged (all of them still match).
- `CRadar::DrawEntityBlip`:
  - the arm64 DWARF lists `CVector2D::ConvertTo2D` inlined at line 1163, right after the airstrip's
    `WorldPosition = ...` copy, where the draft had nothing: a discarded `CVector2D::ConvertTo2D(WorldPosition);`.
    Its load of `x` survives because EarlyCSE gives it to the later `WorldPosition.x += ...` (the `cosf` between is
    readnone), and that is what put the `x` load before the call
    (`docs/symptoms/load-before-a-libm-call-is-a-discarded-inline.md`).
  - the search light radius is `(Width() / m_radarRange) * Radius * 0.6f` (1300:69, :83, :99).
  - the runway sprite's angle is `-gTransformHeading + (dir - 90.0f) * -PI / 180.0f` (1331:101 the heading, :119 the
    operator, :121 the angle). `-gTransformHeading - (dir - 90.0f) * PI / 180.0f` gives the same code on both
    builds: which one the original had is unconfirmed.
- `CMemoryHeap`:
  - `WhereShouldMemoryMove`: `int32 totalSize = (int32)pBlock->blockSize;` and `if (!pNextBlock->isAllocated)` /
    `if (!pBlock->m_pPrevBlock->isAllocated)`. The columns (928:35, 934:18 with the branch at :5, 936:14/:28) fit
    those spellings with the original's `if(` (no space); with them the arm64 compare comes out as `cmp x10, x9`.
    The previous session's lead (swap the `==`) was wrong: the compare stays `totalSize == pBlock->blockSize`.
  - `Init`: `m_pHeapEnd = (HeapBlockDesc *)(m_pHeap + (size - sizeof(HeapBlockDesc)));` (149:40 is the `+` with
    the original's `(HeapBlockDesc*)` cast; the `pBuffer + size` add has no row, as the DAG's reassociation leaves it).
  - `IntegrityCheck`: `blockMemUsed[pBlock->refId] += pBlock->blockSize + sizeof(HeapBlockDesc);` (556:33, the sum in
    64 bits). The DWARF has `size`, `allocatedSize` and the counters as `const 0` only, so the original may not
    assign them at all (unconfirmed; the draft still does, which costs nothing in the code).
- `CObject`:
  - `ProcessTrainCrossingBehaviour`: `Angle = MAX(Angle - step, 0.0f)` / `MIN(Angle + step, 1.3508849f)`, one line
    each at the macro's column (1530:11, 1534:11) (`docs/symptoms/arm64-merged-min-max-is-a-macro-on-one-line.md`).
  - `SpecialEntityCalcCollisionSteps`: every `fStepDistSqr` is `X.MagnitudeSqr() * CTimer::GetTimeStep() *
    CTimer::GetTimeStep()` (1276:52 and :74, 22 columns apart), and the pool-ball test squares the radius with a
    plain `GetBoundRadius() * GetBoundRadius()` (1276:117).
- `CMenuManager::DrawWindow`: the DWARF's `float pos` (2756), set by an `if`/`else` on `Rectangle.bottom <
  Rectangle.top` (2777:17), then used in `PrintString`. `ProcessMenuOptions` case 36: `bFrontEnd_ReloadObrTxtGxt =
  true;` moves after the language change (2094, before the call at 2095); the case still differs in registers.

**Learned**
- `CMemoryHeap::MoveMemory(void *, void **, int32)` is down to the order of the inlined `RemoveHeapFreeBlock`'s two
  loads: swapping them in the optimised IR (`m_pNextFreeBlock` before `m_pPrevFreeBlock`) gives the original's
  bytes exactly. The same body inlined in `Malloc` keeps clang's RHS-first order in the original too, so the body is
  right and something in `MoveMemory`'s context reorders them; I didn't find what (an unused `int32 offset` local at
  982, which the DWARF lists, changes nothing). (**Corrected** in `2026-11-05-0314-fakematch-2013-baintogl-texcreate-memoryheap.md`: `pNewMem` computed before the call does.)
- `SwapColors` (CustomBuildingDNPipeline): the original's widened counter increment has the compare's column
  (476:24, armv7's increment is at 476:46), so it is IndVarSimplify's widened IV from SCEVExpander, not a source
  `i++`. `int32 i` with a `(uint32)` bound widens it too but also widens the compare (`cmp x11, x12`); the original
  keeps the compare at 32 bits. The DWARF's `i` is `uint32`.
- `CObject::ObjectDamage`'s difference is in a tail-duplicated copy of the `SetIsStatic`/`SetMoveSpeed` tail (the
  vtable load is scheduled earlier in one copy only); `ProcessControl` differs in registers only, in the
  explosion's flag masks (698-702).
- #1759 (OSWrapperInt) was claimed by the maintainer, so I left it. Found before seeing that:
  `AND_KeyboardEvent` matches both builds with a positive `if (key != KK_MAX) { ... }` (221:12, 224:15 are a level
  deeper) and `KKDown[key] = pressed ? 1 : 0;` (the `and w8, w19, #1` at 224:17: a plain `pressed` reuses the
  parameter's widening from the entry block). `AND_CurrentThreadAffinityMask` and `OS_KeyboardRequest` differ in
  registers only.

**Next**
- `MoveMemory`'s load order (above); `SwapColors`' `nuw`; `CheckSliderMovement` (the LOD and mouse cases'
  final stores are tail-merged in the original; two `MAX`/`MIN` statements match armv7 but not arm64),
  `DrawStandardMenus`, `ProcessFileActions` (`tbnz` on `found_pack`: a bool kept as `i1`),
  `InitialiseChangedLanguageSettings`, `ProcessMenuOptions` (registers); `CObject::Init`, `ProcessControl`,
  `ObjectDamage`.
