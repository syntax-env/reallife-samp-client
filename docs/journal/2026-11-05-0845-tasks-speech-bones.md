# 2026-11-05: Tasks/Peds/Events: speech contexts, bone tags and the intent of six Task chunks

**Done**

- #1637, #1649, #1650 (PR #2100): intent for Task (5/18), (17/18) and (18/18): cover point types as an enum (names
  ours), three original bugs marked (`CCoverPoint::CanAccomodateAnotherPed`, `AddRelationship`,
  `ComputeTaskCategory`), anims, anim groups and anim flags by name in `TaskAnims.cpp`, and the DWARF's
  `GlobalSpeechContexts` enum as `src/Code/Audio/PC/GlobalSpeechContexts.h`.
- #1640, #1644, #1646, #336, part of #1630: `Say`'s and `CTaskSimpleSay`'s phrases by name across Code/Task, Peds,
  Event and EventHandler; `GetBonePosition`'s and `LookAt`'s bone tags as `BONETAG_*`; PedIK's own bone enum
  replaced with the DWARF's; `CPedScriptedTaskRecordData::m_iStage`'s values described.
- Checks: both builds identical, `tools/dwcmp.py -a --types` unchanged for every changed object (line numbers
  aside), verify-pr ok.

**Learned**

- The DWARF has the speech contexts (`Code/Audio/PC/GlobalSpeechContexts.h`, 361 values, `CONTEXT_GLOBAL_*`),
  which `CPed::Say` takes; the names fit their uses (a cop with a lock-on target says `CONTEXT_GLOBAL_TARGET`, a ped aimed at
  `CONTEXT_GLOBAL_GUN_COOL`), so they are a safe sweep. `SpeechContexts.h` has the per-voice-type ones.
- Bone-tag comments written from guesses were wrong: TaskEmergencyServices called 1 the root and 41/51 the ankles
  (they're `BONETAG_PELVIS` and the thighs), and PedIK's own enum called 2 the pelvis (`BONETAG_SPINE`). Name bone
  tags from `AnimManagerData.h`'s DWARF enum, not from what the code seems to do.
- `CTaskComplexEnterCarAsPassenger`'s target seat is a door's frame id (`CAR_DOOR_*`, `HierarchyIds.h`), 0 for any.

**Next**

- The literal `Say` phrases left in `PedGroup.cpp` and `TaskCarUtils.cpp` (an open PR touched them) and outside
  this area (`conversations.cpp`, `gangwars.cpp`, vehicles).
- `TaskInterior.cpp`'s interior info types (`FindInteriorInfo(3, ...)`) have no names in the DWARF; they belong to
  the Interiors code.
