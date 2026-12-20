# Ped.cpp: every function drafted, function order fixed (chunk #154)

## Done

- Drafted the seven functions `wip/Code/Peds/Ped.cpp` still lacked, from the binary (helper agents on whole-file
  copies): ProcessControl, ProcessBuoyancy, PlayFootSteps and DoFootLanded (with the inline-only statics
  `particleProduceFootSplash`/`particleProduceFootDust`) match; PositionPedOutOfCollision (idiff ~0.84),
  ProcessEntityCollision (~0.72) and PreRenderAfterTest (~0.83) are complete drafts marked `// NONMATCHING`.
- Put the unit's functions in the original's order: our object's function order now equals the original's
  `.text` order. 117/142 matching before, 128/149 after (`funcdiff -q` on the wip object).
- Header additions: `CHaptics::StopContinuousEffect` inline (Haptics.h:41 in the original), the anonymous adhesion
  group enum in `SurfaceTable.h`, `friend class CPed` (and `CPedStuckChecker`, for #159) in `CColPoint`.

## Learned

- The draft's order problems came from where helpers (or earlier sessions) put definitions, not from the draft's
  shape: the DWARF's definition lines give the original's source order (ProcessBuoyancy 2669, ProcessControl 2999,
  ProcessEntityCollision 3634, DoFootLanded 4649, PlayFootSteps 4761, RequestDelayedWeapon 6446), and functions used
  before their definition land after their first user (`docs/decompiling.md` §4.10). Placing them so fixed
  ClearWeapon, SetCurrentWeapon, RemoveWeaponWhenEnteringVehicle, ReplaceWeaponWhenExitingVehicle and
  RemoveWeaponForScriptedCutscene, whose only differences were branches to functions of the unit.
- `UpdateStatLeavingVehicle` (empty, defined at line 9001) sits right after ClearWeapons in the original: the
  destructor refers to it in lines 532-537, which left no code. The draft calls it there (**unconfirmed** whether
  under a condition; nothing in the binary can tell).
- ProcessBuoyancy compares the player's simplest task with 254, `TASK_SIMPLE_CLIMB`; the flag the header calls
  `m_nPhysicalFlags.bForceFullWaterCheck` (bit 27) behaves like a "was in water" flag there (**unconfirmed** name;
  check CPhysical's flag names in the DWARF).
- PlayFootSteps/DoFootLanded: the bloody-footprint counter is the field the DWARF names `m_nTimeOfDeath` (0x758).

## Next

- The three NONMATCHING drafts (their comments say what differs), then the older leftovers in the first comment.
