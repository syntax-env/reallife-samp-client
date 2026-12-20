# 2026-10-24: Code/Animation data, RpAnimBlend and CutsceneMgr from source (#119)

**Done**

- `AnimManagerData.cpp` builds from `src/`: its ~18 KB of tables (the animation name lists, descriptor arrays and
  `CAnimManager::ms_aAnimAssocDefinitions`) were generated from the original's `.data` (the pointers resolved
  through `.symtab`, and the pointers to other objects' globals through the piece's relocations), and matched with
  their strings on the first build.
- `RpAnimBlend.cpp` (10 functions) and `CutsceneMgr.cpp` (12) build from `src/`.
- `wip/Code/Animation/RpAnimBlendClump.cpp`: 35 of 37 functions match; the two main-association searches are
  shorter (its first comment says why).
- Headers: `CutsceneMgr.h` (from the reference), `CAnimManager::AnimDescriptor`/`AnimAssocDefinition`, the RW
  macro `RtQuatUnitConvertToMatrix`, `CDirectory::IsEmpty` (inline), `CAnimBlendAssociation::GetList` and its
  accessors, `ANIMBLENDASSOC_FROM_LINK`, `CAnimBlendClumpData`'s friends; `SetNumberOfFrames` calls
  `SetNumberOfBones` (as its inlined copy does). `ASSOC_IGNORE_PARTIAL_SCALE` is now `ASSOC_PARTIAL`.

**Learned**

- Three new symptoms: `switch-case-order-sets-literal-pool`, `list-walk-load-at-loop-top` and
  `counter-post-increment-in-compare`.
- `CStreaming` flags: 2 is "game required", 4 "mission required" (`STREAMING_GAME_REQUIRED`,
  `STREAMING_MISSION_REQUIRED`); `CutsceneMgr` only matched once they were the right way round.

**Next**

- `AnimManager.cpp` (7.5 KB, half of it `LoadAnimFile(RwStream *, ...)`), then `RpAnimBlendClump`'s two searches.
