# 2026-10-31: gamelogic.cpp, RestorePlayerStuffDuringResurrection and UpdateSkip match (chunk #88)

**Done**

- `tools/dwcmp.py` (PR #915's inlined-call comparison) on `wip/Code/Control/gamelogic.cpp` pointed at every fix:
  - `RestorePlayerStuffDuringResurrection` matches: the DWARF's `pPlayer` is declared at the top (line 1094) and
    assigned from `GetPlayerInfoForThisPlayerPed()` after `ClearSkip` (line 1102, column 24 = the method name);
    the five stores at the end follow the line table (`SetAreaCode(0)` 1157, `m_pLastEntryExit` 1158,
    `ClearEntryExitStack()` 1159, `CGame::currArea` 1161, `bInPoliceStation` 1162); and the unused
    `bool bRebuildPlayer = false;` (line 1188, const 0) before `pClothes`.
  - `UpdateSkip` matches: only the literal pool order differed, which is ISel's block order (reverse post-order,
    so the switch's case-list order). `tools/emptycases.py` found it: one empty `case 0: break;` before `case 1:`
    (or before `case 2:`; 0 or 5, unconfirmed). Also the DWARF's `Distance`/`Temp` locals declared at the block's
    top and `GetForward() * 0.4f` (the original inlines `operator*(const CVector &, float)`).
  - `Update` (still 4816 against 4832): its locals and inlined calls now agree with the DWARF (each case's
    `CVector Temp` inside the `if (TimeSinceEvent ...)` block, the 2-player distance block written as the line
    table has it: `if (bLimitPlayerDistance && CWorld::Players[0].pPed && CWorld::Players[1].pPed)` with
    `VecToOther`/`PlayerDist` declared first).
- 26/29 to 28/29.

**Learned**

- In `Update`'s WASTED and BUSTED copies the original reloads `m_pMyVehicle` and the status byte for
  `SetStatus(STATUS_ABANDONED)`, but not `pPed`; the reload of `Players[0].pPed` after `CleanUpOldReference` has
  line 556 column 8 (the call statement's column) in the original, the next line's in ours. So the 556 statement
  reads `pPed` after the call (a macro, most likely). Tried and ruled out: a macro that also stores NULL (two
  stores), a `lifetime.end` of an escaped local inserted between the test and the store (IR surgery; no change).

**Next**

- `Update`: find the line 556 construct (a macro reading `pPlayerInfo->pPed` after the call?), then the unit can
  move to `src/`.
