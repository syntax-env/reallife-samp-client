# 2026-10-30: AERadioTrackManager second pass (37/42)

## Done

- Chunk #37 (Code/Audio/AERadioTrackManager.cpp): eight more functions match in `wip/`, 37 of 42 now (was 29).
  The unit stays in `wip/`; its first comment lists what's left. `make` is identical (the unit is still linked
  from its piece).
- The five "track OK flag" functions match: ChooseMusicTrackIndex, ChooseIdentIndex, ChooseAdvertIndex,
  ChooseTalkRadioShow and ChooseDJBanterIndexFromList, and ChooseDJBanterIndex with them (its tail call's offset
  only).
- StartRadio(Int8, Int8, float, Bool8) matches, and once it was the right size CheckForStationRetuneDuringPause
  inlines it and matches too.
- CheckForStationRetune: 540 bytes against 532 (was 544); see Next.
- No FAKEMATCH. The changes follow the DWARF: the locals now have the original's names and declarations
  (`bDuplicateTrack`, `DuplicateCheckCount`, `DJBanterOffsetIndex`, `NumDJBanterVariations`, `CurrentTimeMs`,
  `PlayStartDelayTimeMs`, ...), and the inlined `IsRemovedTrack`'s `DW_AT_call_line` is its own statement.
- Two drafted behaviours were wrong, and the binary shows it: StartRadio has no `else if (IsRadioOn()) return;` when
  the game isn't paused, and both retune functions call `StopRadio` only in the `else` of the
  `StationID == RS_OFF` test (the original branches past the call). CheckForStationRetune's status test is three
  `==` tests (unsigned `cmp #3; blo`), and its `DJBanterIndex` is `List[Station][0] + (offset + start) % count`.

## Learned

- The flag: the original keeps it because the source sets it from the inlined helper (`if (IsRemovedTrack(x))
  bDuplicateTrack = TRUE; } while (bDuplicateTrack);`). The helper's `|` chain and the flag become one `or`, and
  SelectionDAG splits it into branches, flag first. `docs/symptoms/flag-compared-with-1-before-inlined-or-chain.md`.
  Putting the index first in the history compare (`Index == History[i]`) also moved the `sxtb` of an `Int8` index up
  to the call.
- StartRadio needed a sweep: 336 combinations of clamp form, first test and second test, compiled 32 at a time from
  a script. Only an `if` clamp with `!= RS_OFF` / `== RS_OFF` tests threads the second test the original's way,
  because InstCombine folds `<=`/`<` tests over the clamp's select to the parameter before JumpThreading, and
  LazyValueInfo can't relate a `>` test to it. JumpThreading also won't thread into a loop header, so the threading
  has to happen on the other edge. `docs/symptoms/clamped-value-tested-with-equality-threads.md`.
- A GOT address loaded again between two calls in consecutive statements is a block boundary: there, the first call
  was in an `else`. `docs/symptoms/got-reload-between-calls-means-else.md`.
- CheckForStationRetune calls StartRadio with the station variable, not `RS_OFF`, so the inliner sees no constant
  argument and leaves it out of line (CheckForStationRetuneDuringPause, which passes `RS_OFF`, inlines it).
  `docs/symptoms/call-not-inlined-when-argument-is-a-variable.md`.
- SimplifyCFG's sinking of common tails (`SinkCommonCodeFromPredecessors`) is on in this clang. It needs the merge
  block to have at most one conditional predecessor, so an else-if chain inside an outer `if` never sinks (checked
  with small test files). When checking a test file's IR for `.sink.split`, don't grep for "sink": the file name ends
  up in the metadata.

## Next

- CheckForStationRetune: the script/next/last retune blocks. The original stores in source order and tail-merges
  the last three stores of all three blocks (line 0) and the Pending store of next/last; ours schedules the
  DisplayNewStationName store first. Maybe a different store order or types in those blocks.
- TrackRadioStation (4 bytes), then the same-size ones: Service, Reset, DisplayRadioStationName (swapping the vadd's
  source operands didn't change it).
