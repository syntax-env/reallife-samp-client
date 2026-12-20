# 2026-10-30: Audio closer pass (#33, #36, #37): AERadioTrackManager 38/42

**Done**
- `wip/Code/Audio/AERadioTrackManager.cpp` (#37): `DisplayRadioStationName` matches, 38 of 42 functions now. The
  first argument of its `CMaths::Min` is a subtraction, `RsGlobal.screenHeight - RsGlobal.screenHeight / 448.0f *
  20.0f`, not the sum `h / -448.0f * 20.0f + h` the draft had. The draft comment now says what is left (Service,
  Reset, TrackRadioStation, CheckForStationRetune).
- #33 (`AEMP3BankLoader` 26/27, `AEAudioEnvironment` 3/6) and #36 (`AEPedSpeechAudioEntity` 69/73): no source change
  matched anything more, so no pull requests for them. What was learned is below.

**Learned**
- Why the swapped `vadd` in `DisplayRadioStationName` resisted reordering. Reassociate puts the lower-ranked operand
  first (`h + X`), then the next InstCombine puts the more complex operand first. The `sitofp` of `h` is a cast
  (complexity 4) and `X` is an `fmul` (5), so InstCombine gives `X + h` whichever way the sum is written. The original's
  `vadd h, X` with a `vdiv` by -448 is what the DAG combiner makes of `h - h / 448.0f * 20.0f`: it negates the
  subtracted expression for free by negating the divisor, and builds `fadd h, ...`. §4.6 already has the
  `CHud::GetYPosBasedOnHealth` row for this shape. So when a sum's operands won't swap and one of them holds a negative
  constant, try the subtraction.
- `AEMP3BankLoader` `TryLoadSound` (#33), from the line table and an IR dump (`-mllvm -print-after-all`):
  - The third trimming loop's condition is at line 177 with the load at column 11 and both tests at column 27, so it is
    most likely `while (*end > -testVal && dataSize > 1024 && *end < testVal)` with `end = data + dataSize / 2 - 1`.
    The body is `dataSize -= 2;` on line 178, so `end--` comes after it.
  - Our first loop compiles exactly like the original's *third* loop: the header holds the whole condition, and
    InstCombine merges the two `*data` tests into a range check behind the `dataSize` test.
  - The original's first loop keeps `*data > -testVal` alone in the latch, and `dataSize > 1024` and `*data < testVal`
    in the header with no range check. That is a loop that was rotated while its header held only the first test.
  - In our build, the first SimplifyCFG already folds the `dataSize` test into the first block (a load from an alloca
    can be speculated), and the post-EarlyCSE SimplifyCFG folds the third test in. Making the `dataSize` test cost two
    bonus instructions in the IR (`!(dataSize <= 1024)`) didn't help: the later SimplifyCFGs fold it anyway.
  - **Unconfirmed:** what kept the original's first block apart. Writing the third loop the `*end` way changes the
    function's strength reduction (1052 bytes, worse) while the first loop is still wrong.
  - Several spellings of the first loop compile identically: body order, `for`, `++data`, `1024u`, comma body.
- `AEAudioEnvironment`'s boom-mike clamp (#33): sixteen `MIN`/`MAX` macro nestings, argument orders and float, double
  and int constants were tried, and all came out at least as far off as the ternary. The original's three selects are
  `select(d < 0.5, select(d < 0, 0, M), M)` with `M = MIN(d, 0.5f)`. That is InstCombine's fold of
  `MAX(0.0f, MIN(d, 0.5f))` while the condition's copy of `MIN` still has one use. In the original, the `- 0.5f` of
  `fDistToPlayer` is at `Maths.h:0:9`, a merged location.
- `AEPedSpeechAudioEntity` `RequestPedConversation` (#36):
  - The DWARF has a local `CVector RelativePosition` (line 866) that the draft lacks. The two distance tests are
    `if (RelativePosition.MagnitudeSqr() > 1600.0f)` (line 923, `>` at column 38, and line 926), each after an
    assignment. Adding it changes nothing in the code.
  - Every `ret` in the original carries line 890, column 34, which is inside the function (864..~943) and not its
    closing brace. clang only gives a `ret` a return statement's location when one store to the return value
    dominates it, so the original probably has a different return structure. **Unconfirmed.**
  - Writing the reservation as `if (...) {...; return true;} else return false;`, as `== true`, or with the else
    branch first didn't move the reserve-failure branch from the success epilogue to the early one. That choice is
    BranchFolding's tail merge after block placement.

**Next**
- #37: TrackRadioStation's and CheckForStationRetune's sizes (block placement and store scheduling), then Service and
  Reset (same-size, two of them could go in `config/nonmatching.csv` once the other two match).
- #36: find the return structure behind line 890:34. RequestPedConversation is 8 bytes short, and the two
  `DisablePedSpeech*` functions follow from it.
