# 2026-10-30: gamelogic.cpp Update uses pPlayerInfo (#88, still in wip)

Third pass over `wip/Code/Control/gamelogic.cpp` (26/29, unchanged).

## Done

- `CGameLogic::Update` is 4816 bytes against 4832 (was 4820): the `-100` score clamp now matches (`subs; it lt`).
  The line table's columns say the original goes through the DWARF's `pPlayerInfo` (line 185) where the draft had
  `CWorld::Players[P].` and `CWorld::Players[0].`: `pPlayerInfo->pPed->m_pMyVehicle` puts `m_pMyVehicle` 19 columns
  after the statement or condition start (lines 343, 550, 557, 559, 561, 645), `pPlayerInfo->Score` 13 (330, 541),
  and `ClearAdrenaline`/`KillPlayer` on lines 273/274 differ by exactly `pPed->`. The P loop now sets
  `pPlayerInfo = &CWorld::Players[P];` and the cases use it (set to `&CWorld::Players[0]` before the switch:
  a constant leaves no location, so where is **unconfirmed**). With that, `MAX(0, pPlayerInfo->Score - 100)`
  gives the original's `it lt` (with `CWorld::Players[0].Score` it didn't); the Bribe clamp stays `MAX(x, 0)`.
- The WASTED penalty is two nested ifs, `if (!IsCoopGameGoingOn())` (line 319, condition column 10) and
  `if (bPenaltyForDeathApplies)` (line 322, column 11, the global's load at the condition's start), as the columns
  show; no code change.

## Learned

- The WASTED/BUSTED `SetStatus(STATUS_ABANDONED)` reload isn't a MemDep scan or block limit or load PRE: none of
  `-memdep-block-scan-limit`, `-memdep-block-number-limit`, `-enable-load-pre=false` or
  `-available-load-scan-limit` brings it back in ours (diagnostic only). The third copy has the same columns and
  matches, so the difference is in what precedes copies 1 and 2 (their `pPed` comes from before the clamp; copy 3
  loads it fresh at 645:23).
- Line 556's `CleanUpOldReference` call has the statement's column (8), not the method name's, unlike every other
  member call in the function: a macro or a static helper (**unconfirmed**; the same in all three copies).

## Next

- The reload (see the draft's first comment); UpdateSkip and RestorePlayerStuffDuringResurrection are same-size and
  could go in `config/nonmatching.csv` once Update matches.
