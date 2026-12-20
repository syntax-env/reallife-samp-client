# gamelogic.cpp moves to src/ (chunk #88)

## Done

- `CGameLogic::Update` matches (4816 → 4832 bytes), so `Code/Control/gamelogic.cpp` builds from `src/` with all 29
  functions; `make` is identical.
  - The original's `CleanUpOldReference` calls (three in Update, one in RestorePlayerStuffDuringResurrection) sit at
    the statement's column, with the null test (where there is one) and the load after the call on the same row.
    `remote.cpp`'s TakeRemoteControlOfCar shows the same, so it's a shared macro: `CLEAR_REFERENCE(p)` in
    `src/Code/Core/Entity.h`, `if (p) { (p)->CleanUpOldReference((CEntity **)&(p)); }` (name unconfirmed).
  - The debug compiler's `-debug-only=gvn` trace shows why the `if` matters in Update: the macro's join makes GVN PRE
    line 350's `Players[0].pPed` load into the call's block (no debug location: that's the "reload at the call's
    row"), and the join's phi takes the other path's value through GVN's nonlocal `inttoptr` coercion; the
    `SetStatus` block's `m_pMyVehicle` address then doesn't must-alias the test's, so the `pDriver = NULL` store
    clobbers it and the vehicle and status byte are reloaded (no if-conversion), as in the WASTED and BUSTED cases. A
    macro without the `if` changes nothing (4816).
  - Moving to `src/` showed one more difference funcdiff ignores: ResetStuffUponResurrection's literal pool had
    `CCarCtrl::CountDownToCarsAtStart` and `CPopulation::m_CountDownToPedsAtStart` swapped; the line table has the
    CarCtrl store first (line 167, col 35 is its `=`), so the two statements were in the wrong order.
  - DWARF fixes with the same bytes (`tools/dwcmp.py`): FindCityClosestToPoint's locals (NearestDist, NearestCity,
    TestDist: Vegas tested first, then San Fierro, as the original's `movlt #3`/`#2` order shows), PassTime through
    `CClock::GetGameClockMinutes()`/`GetGameClockHours()`, `farClip`, `GetIsStanding()`, `CPlayerPed::GetWantedLevel()`,
    ForceDeathRestart's `pPlayerInfo`.

## Learned

- `docs/symptoms/reference-macro-call-on-the-statement-column.md`: a call on the statement's column is a macro; a
  macro's `if` can change GVN's results even when the test folds away later.
- Earlier notes said the draft's DWARF agreed everywhere: dwcmp still lists CalcDistanceToForbiddenTrainCrossing's
  locals (Dist, Bridge), StopPlayerMovingFromDirection's local order and the static initializer's calls (first
  comment of the file).

## Next

- Other units with `x->CleanUpOldReference(&x)` (`grep -rn CleanUpOldReference src wip`): check their columns and use
  the macro where the line table shows it (same bytes where they already match). `RegisterReference` calls also sit
  at the statement's column (SetUpSkip, TakeRemoteControlOfCar): probably a sibling macro, form unknown.
