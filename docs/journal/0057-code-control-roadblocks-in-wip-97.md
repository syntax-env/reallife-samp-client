# 2026-10-20: Code/Control roadblocks in wip (#97)

**Done**

- `Code/Control/roadblocks.cpp` is written and waits in `wip/`. 5 of its 8 functions match: `Init`,
  `ClearScriptRoadBlocks`, `GenerateRoadBlocks`, `RegisterScriptRoadBlock` and `ClearSpaceForRoadBlockObject`.
  - `GetRoadBlockNodeInfo` and `GenerateRoadBlockPedsForCar` are the same size as the original and differ in register
    allocation and store placement.
  - `CreateRoadBlockBetween2Points` is 3240 bytes against 3260.
- Headers for it:
  - From the reference: `Core/Fire.h` (plus `gFireManager`) and `Peds/pedplacement.h`.
  - `CZoneInfo` and `CPopCycle::m_pCurrZoneInfo`, `CTaskSimpleStandStill`, the inline `CTaskComplexWanderCop`
    constructor, `CVisibilityPlugins::SetClumpAlpha`, `CCarCtrl::JoinCarWithRoadSystem` and
    `CPopulation::PickRiotRoadBlockCar`.

**Learned**

- `CreateRoadBlockBetween2Points`'s frame was 8 bytes too big. Struct copies of a `CVector` into a `CMatrix` row
  (`OurMat.GetForward() = DiffUnit`) become a `memcpy` that clang lowers with a NEON `d` register, and that raises the
  source local's alignment to 8. The original copies element-wise: `ldm`/`ldrd` into core registers, and stores
  relative to `sp`. Symptom row in `docs/decompiling.md`.
- `(CGeneral::GetRandomNumber() & 255) < 64` and similar bit tests come out as `and #0xc0; cmp #0x40` (unconfirmed which
  source form the original used; both compile the same).
- `tools/permuter.py` needs `-I` with the source's own directory when the file uses relative includes. It compiles a
  copy in a temporary directory.

**Next**

- Another chunk; come back to `roadblocks.cpp` (#97) with fresh eyes.
