# 2026-10-31: streaming pass with the debug compiler (#65)

**Done**
- `wip/Code/Renderer/streaming.cpp`: 98/127 to 101/127 (`make report` counts). Now matching:
  - `StreamOneNewCar`: the taxi choice ends with `if (TaxiToLoad != -1) { MI = TaxiToLoad; LastLoadedTaxi =
    TaxiToLoad; }` inside the `HasModelLoaded` block (the store's column 21 is depth 5), then `if (MI < 0)` picks
    the random group (`Group` at depth 4). That gives the original's `cmp r0, #1` on the last taxi test
    (`docs/symptoms/cmp-1-when-the-true-successor-is-the-next-block.md`).
  - `DeleteRwObjectsBehindCameraInSectorList`: the player test is `m_pEntityStandingOn != pEntity` (the original
    loads +0x588, not `m_pMyVehicle` at +0x590): a logic fix. Both sector-list deleters read `m_pRwObject` directly
    (`dwcmp`: no inlined `GetRwObject`).
  - `DeleteRwObjectsInSectorList`: `if (flags) continue; DeleteRwObject();` (the call at depth 3 on line 3647).
- DWARF fidelity, no byte change: `GetCdPosnAndSize` computes the position itself (lines 367-373, no inlined
  `GetCdPosn`); `GetModelCDName` declares `cd` and the `static char name[64]` inside an `if (GetCdPosnAndSize(...))`
  block (lines 440-446, `return "txd"` after it); `DeleteLeastUsedEntityRwObject` takes one `GetPosition` of
  `pLod ? pLod : pEntity` and walks `m_pLod` directly (line 4232; `CEntity` now befriends `CStreaming`).

**Learned**
- `cmp #1; bne` vs `cbz` on a bool call result is decided by block order: SelectionDAGBuilder inverts a branch
  whose true successor is the next block with an `xor`, which becomes `setne x, 1`. No IR-level `xor` is needed.

**Next**
- Sizes still differ: `RemoveModel` (register choice only; logic and line depths agree), `GetNextFileOnCd`,
  `RequestModelStream`, `ConvertBufferToObject` (rebuild from its line table, 1608-2023), `StreamZoneModels(_Gangs)`,
  `DeleteLeastUsedEntityRwObject` (two more stack slots; line 4239's columns suggest macros for the fade distance).
