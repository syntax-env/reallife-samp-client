# 2026-10-30: script10 command fixes (#96)

A closer pass on `wip/Code/Control/script10.cpp` with the per-case comparison script
(`casediff.py`, see the earlier 2026-10-30 script10 entry). The function count is unchanged (37/39). Several cases
had logic slips, now fixed, and `ProcessCommands1900To1999` went from 6696 to 6680 bytes against 6676, with its
frame matching.

## Done

- **Logic:**
  - 1904 (SET_CHAR_IS_TARGET_PRIORITY) sets `bThisPedIsATargetPriority` (word 0x488, bit 29), not
    `bTestForBlockedPositions`.
  - 1996 sets `bDisablePlayerEnterCar` to `ScriptParams[1] == 0` (the draft had it inverted).
  - 1993 constructs `CTaskComplexGoPickUpEntity` with `ANIM_CARRY_BOX` (81), not `ANIM_STD_PED`.
  - 1924 goes through `CWorld::Players[i].PlayerPedData.m_pClothes`, as the original does, instead of
    `pPed->GetPlayerData()`.
- **Shapes:**
  - 1955 and 1935 have the DWARF's case locals (`iOtherPedID`, `fSeekRadius`, `fAimRadius`, `pSecondPed`;
    `bUsePlayerLaunchForce`), which read the parameters before `new`.
  - 1949-1951 set the crane state before the water fog (the stores came out in the other order).
  - 1958 passes `GetNearestTag` a temporary and stores the result with one `*(CVector *)&ScriptParams[0] = TempCoors`.
    That removed 16 bytes of frame, so every case's shared epilogue now matches.

## Learned

- When many cases of a command handler differ only in the shared epilogue (`ldr r1, [sp, #N]` for the stack guard),
  the frame size is the problem. Here it came from one case's use of a function-scope vector as a call argument.

## Next

The draft's first comment lists the cases still flagged. 1873 in the 1800 handler reads all eight parameters
before the pool lookup, and the DWARF has no case locals for it.
