# 2026-11-03: the hand-written headers match the arm64 DWARF (#1678)

**Done**

- `tools/dwarf2h.py --check-src` compiles its checks for the binary's architecture: an ELF64 sets `GTASA_ARCH=arm64`
  for `tools/cc.sh`, unless it's already set. Before this, it compiled for armv7 against the arm64 DWARF, so 336
  headers failed only because the checks were built for the wrong target.
- With the right target, 543/555 headers passed. These changes fix the 12 that didn't, and now 555/555 pass on
  arm64. armv7 still passes (558/558).
  - **`DWORD` is per architecture.** The arm64 DWARF declares it `unsigned int` on `msvc_pch_emu.h:245`; armv7's
    declares it `long unsigned int` on line 247. The neighbouring typedefs sit on the same lines in both. So it's a
    64-bit-first conditional. This fixed `CAEWaveDecoder` (its `WaveHeader`) and `win.h`'s `JoyStruct`.
  - **`CVehicleSaveStructure::m_Matrix`** is `CMatrixSerialize` on arm64 (line 846) and `CMatrix` on armv7 (line
    848); `m_VehicleCreatedBy` is on line 850 in both.
  - **`RpHAnimKeyFrame` and `RtAnimKeyFrameHeader`** have a `RwUInt32 padding` member only on arm64 (lines 116 and
    288, between members whose lines agree).
  - **Packed to 4:** in the arm64 DWARF, these classes have pointers at 4-aligned offsets.
    - `CObject`: `m_pObjectInfo` at 452, 504 bytes. A pack of 2 would put `m_remapTxdName` at 470; the original
      has 472.
    - `CPickup`: `pObject` at 4.
    - `CPhone`: `apMessages` at 12.
    - `CGarage`: `m_DoorAudioEntity` at 84.

    Each class is wrapped in `#pragma pack(push, 4)` / `pop`, which changes nothing on armv7 (no member there aligns
    above 4). Fixing `CObject` also fixed `CCutsceneObject`, `CHandObject` and `CProjectile`.
- The conditionals are written `#if defined(__aarch64__)`, as `Pools.h` and `arch64define.h` do. The original's
  macro is unconfirmed.
- Checks:
  - `make` (armv7) is identical, and the format check passes.
  - `make ARCH=arm64` couldn't run on this machine: its NDK copy has no `platforms/android-24/arch-arm64`, which the
    arm64 split needs for `crtbegin_so.o`. `make diff ARCH=arm64` (no relink) is in the PR.

**Learned**

- Compare the two DWARFs' `DW_AT_decl_line`s when a type differs. A member or typedef on another line, or present
  in only one, is the original's own conditional. Members on the same lines with different offsets point to packing.

**Next**

- `make ARCH=arm64` on a machine with the full NDK (or CI's arm64 step): the packed classes and `DWORD` change the
  arm64 layout of every unit that uses them, so `tools/arm64link.py --write` may now link more units.
