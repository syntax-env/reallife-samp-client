# 2026-10-31: AERadioTrackManager from source (chunk #37 closed)

**Done:** `Code/Audio/AERadioTrackManager.cpp` builds from `src/` (42/42 functions), and with it the whole of chunk
#37. The four functions that were left:

- **CheckForStationRetune** (540 bytes against 532): each retune block sets `m_nLastRetuneTimeMs` before the two
  flags. `GetTimeInMilliseconds` is inlined at 1837/1847/1857, right after each block's own statements. Of the six
  store orders, only this one matched (`docs/symptoms/tail-merged-stores-source-order-from-inlined-lines.md`). The
  local is `NewStationID`, as in the DWARF.
- **TrackRadioStation** (1432 bytes against 1436): rewritten with the DWARF's locals.
  - Function-scope `int i`; `TrackIndex`/`LastMonth`, `GameClockDaysPassed`/`GameClockHoursPassed`, and
    `TotalTrackingPeriodMs = 0`/`CurrentTimeMs`/`TrackingTimeMs`.
  - Block-scoped `int i2` for the unrolled copies.
  - The slot loop is `TotalTrackingPeriodMs += ...; if (TrackingTimeMs <= TotalTrackingPeriodMs)`, with the play
    time `TrackingTimeMs - (TotalTrackingPeriodMs - TrackingPeriodsMs[i])`.
  - The double `ResolveProbability` is an `else if (ResolveProbability(0.5f))` with the second call repeated in both
    arms (hoisted; the DWARF has no flag locals: 2206:11, 2210:7, 2224:7).
  - The elapsed-time chain is `else if (... <= (Total + 160000)) {...} else return false;` (2154:5/46, 2173:10/51,
    2180:10/51).

  The locals and loop form moved the shared `return false` block; the chain's form alone didn't (the old
  `else { if (> ...) return false; ...}` gives the same code with the new locals). Once the layout matched, two
  **logic bugs** were left in the literal pool: the elapsed time is clamped with `CMaths::Max(..., 7000.0f)` (not
  `0.0f`) and the intro's play time with `CMaths::Min(..., 5000.0f)` (not `7000.0f`)
  (`docs/symptoms/literal-pool-word-differs-wrong-float-constant.md`).
- **Service** (same size): the `-8` test is `PlayingTrackID == TrackIDs[1] || (PlayingTrackID == TrackIDs[0] &&
  TrackIDs[1] == -1)`. The columns fit it: `||` at 472:72, the `TrackIDs[0]` load at 111, `&&` at 140. The draft had
  the inner pair the other way round.
- **Reset** (same size): `m_bPlayRadioDuringPause = false;` comes later than `m_bReadyToRetune` (after
  `m_nRetuneTimeMs`): the merged `strh` keeps line 754 but goes where the later store is
  (`docs/symptoms/merged-byte-store-scheduled-at-the-later-assignment.md`). **Unconfirmed** exactly where between
  `m_nRetuneTimeMs` and `m_nScriptRetuneStationID` (line 761) it is; the code is the same.

**Learned:** with a draft whose locals differ from the DWARF, block-placement variants (here the `return false`
chain) can't be judged. Rewrite to the DWARF's locals first, then look at what's left.
