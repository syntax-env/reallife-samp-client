# 2026-10-20: Code/RwStuff NodeNamePlugin, PipelinePlugin, RwCam, MemoryMgr, TexturePool, TxdLoad and TxdStore (#150, 7 of 10)

**Done**

- Seven `Code/RwStuff` units build from source, with every function matching:
  - `NodeNamePlugin` (9 functions) and `PipelinePlugin` (8).
  - `RwCam` (2).
  - `MemoryMgr` (31).
  - `TexturePool` (no code).
  - `TxdLoad` (12).
  - `TxdStore` (31).
- 130 units now build from source.
- New headers:
  - `Animation/MemoryHeap.h` (the inline accessors the memory manager uses) and `Templates/gtastack.h`.
  - A partial `RWMBR/SDK/src/texdb/batexdb.h`: `TDBArray::Find`, and `TextureDatabaseRuntime` with its inline
    `SetParentName` and `IsRegistered`.
  - `CTxdStore` in full, with its inline slot accessors.
  - `CSprite2d::DrawRect` and `CLoadingScreen::RenderSplash`.
  - `RwCameraGetZRaster`, `RwEngineGetVideoModeInfo` and `RwEngineGetCurrentVideoMode`.
- `CRect`'s four-float constructor is `(left, bottom, right, top)` and stores in that order: the DWARF's parameter
  names and `ConvertingTexturesScreen`'s stores both show it.
  - `IplStore` was its one user. Rewritten as `worldBB(-3000, -3000, 3000, 3000)`, it still matches; its stores
    agree with the new order too.
- `ClumpLoad`, `handy` and `lights` are the rest of #150.

**Learned**

- When the original drops stores that ours keeps, look for code between them and the store that overwrites them.
  - In `InitMemoryTracking`, the original's `PopMemId()` comes before the clearing loop. That lets dead-store
    elimination remove the intermediate `m_id`/heap stores across the `malloc` calls.
  - With the loop in between, the overwrite sits in another block and the stores stay.
- Two inlined copies of a helper in the DWARF can mean the source repeated a whole tail. `InternalRealloc` has
  `InternalMalloc` plus the copy-and-free in both branches. Tail merging kept only part of the duplication, which is
  why a shared tail came out 12 bytes shorter.
- A compare's operand order follows the source: `ms_curDB != db` gives `cmp r0, r4`.

**Next**

- `ClumpLoad`, `handy` and `lights` (#150), then `weather` (#80).
