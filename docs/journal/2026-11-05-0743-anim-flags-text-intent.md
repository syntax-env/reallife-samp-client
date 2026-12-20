# 2026-11-05: the animation frame and association flags named, Text explained (#1651, #1586, #322, #1587, #1588)

**Done**

- `AnimBlendFrameData::Flags` gets names (`ANIMFRAME_*` in `AnimBlendClumpData.h`), and the association flags the
  velocity extraction tests get theirs (`ASSOC_HAS_TRANSLATION` 0x40, `ASSOC_HAS_X_TRANSLATION` 0x80,
  `ASSOC_PARTIAL_NO_BLEND_WEIGHT` 0x400, `ASSOC_IGNORE_TRANSLATION` 0x2000). Neither set is in the DWARF (macros) (**corrected** 2026-11-05: the association flags are, as the anonymous enum `ABA_FLAG_*` at AnimBlendAssociation.h:49, which `dwarf2h.py` dropped then; see `2026-11-05-1054-weapons-door-audio-names.md`):
  the names are ours, marked so, chosen from `AnimBlendUpdate.cpp`'s uses. Used in `AnimBlendUpdate.cpp`,
  `RpAnimBlendClump.cpp` and `CutsceneMgr_overlay.cpp` (with its streaming flags, 0x1c).
- Comments: the GXT file's chunks, the key offsets `CKeyArray::Update` turns into pointers, `GxtCharToAscii`'s
  Latin-1 mapping, the message queues and their `~1~`/`~a~` insertion, the keyframe times `CalcTotalTime` turns into
  steps, `strcmpIgnoringDigits`.
- Checks: both builds identical; `dwcmp -a --types` unchanged but for line numbers.

**Next**

- `IKChain.cpp:41` still tests frame flags 0x20 and 0x80 by value (`ANIMFRAME_UPDATED_OFFSCREEN`, `ANIMFRAME_UPDATED`):
  left to the Ragdoll chunk's naming. `AnimManagerData.cpp`'s descriptor tables still spell their default flags as
  numbers (0x100, 0x800 and 0x1000 have no names yet).
- Frame flags 0x2 and 0x4 are tested but no code sets them (unconfirmed: check the original for stores to
  `AnimBlendFrameData::Flags`).
