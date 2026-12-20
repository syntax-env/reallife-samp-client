# 2026-10-19: Transmission, VehicleAnimGroupData, WaterCreatures (#194)

**Done**

- `Code/Vehicles/Transmission.cpp` (6 functions), `VehicleAnimGroupData.cpp` (5) and `WaterCreatures.cpp` (20) build
  from source. All 31 functions match, and the library is identical with 88 units from source. Two FAKEMATCHes with
  cleanup issues: #238 (a clamp in `CalculateDriveAcceleration`), #239 (the speed-burst reset in
  `WaterCreature_c::Update`).
- New partial headers: `Animation/AnimBlendSequence.h`, `AnimBlendHierarchy.h` and `AnimBlendKeyFrame.h`;
  `CAnimBlendStaticAssociation` in `AnimBlendAssociation.h`; `Vehicles/VehicleAnimGroupData.h`, `WaterCreatures.h`
  and `WaterLevel.h`.

**Learned**

- `CEntity::CFlags::bdummy` is a full-width bitfield (`uint32 bdummy : 32`). Clang writes its DWARF exactly like a
  plain member's. Only as a bitfield do writes to `m_nFlags` become the original's 64-bit `ldrd`/`strd`. The other
  decompiled units are unaffected. `tools/dwarf2h.py --check-src` skips its `offsetof` (`FULL_WIDTH_BITFIELDS`).
- `CGeneral::GetRandomNumberInRange(int, int)` has no `+ 1`; `General.h` had one (no decompiled unit used it yet).
- `CalculateDriveAcceleration` is self-recursive in the source. The compiler turned the recursion into the loop.
- Symptom rows for those, for `MIN`'s double evaluation and for the order of case groups in a jump table.

**Next**

- More unit chunks.
