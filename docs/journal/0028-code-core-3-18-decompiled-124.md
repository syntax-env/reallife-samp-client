# 2026-10-19: Code/Core (3/18) decompiled (#124)

**Done**

- `Code/Core/accident.cpp`, `Clock.cpp`, `Crime.cpp`, `Debug.cpp`, `Directory.cpp` and `Dummy.cpp` build from source,
  and `animViewer.cpp` and `DebugBugVisualiser.cpp` (no code) as comment-only sources (58 functions); the library is
  identical with 30 units from source. Stacked on #218 for `Core/Dummy.h`.
- New headers: `Core/Accident.h`, `Core/Clock.h`, `Core/Directory.h`, partial `Core/fileMgr.h` (with
  `ReadEndian`'s body, unconfirmed), `Text/text.h` and `Text/messages.h`; additions to `Core/Debug.h`,
  `Core/Dummy.h`, `Core/Stats.h`, `Peds/Ped.h` (`IsPedPointerValid`), `Peds/PlayerPed.h` (`GetWantedLevel`'s body) and
  `OSWrapper/OS_BASE/OS/OSFile.h`.
- FAKEMATCH cleanup #219: `GetNearestFreeAccidentExceptThisOne`'s locals declared against the DWARF's order.

**Learned**

- The line table (`tools/lines.py`) found two shapes no permutation would have: `CAccidentManager`'s loops increment
  `i` mid-body in a `while` (line 93 between the element on 92 and the test on 94), and `CClock`'s rollovers are
  ordered days-then-hours inside the loop.
- A `cmp #31; bls` against our `cmp #32; blo` isn't the operand or its type: the `if` body wasn't the next block when
  the branch was selected. `CClock::NormaliseGameClock` writes its day and month rollovers as one-shot `while` loops.
- `printf("...\n")` becomes `puts` with a fresh string in an unmergeable `.rodata`; a literal passed to `puts` lands in
  `.rodata.str1.1`, which ld moves at link time (`CDirectory::AddItem`).
- `CAccident` declares constructors and a destructor in the DWARF that no unit defines; declaring them makes
  `CAccidentManager` call them, so `Accident.h` leaves them out (with a comment).
- `CClock::Update` tests cheat 18, `FASTWEATHER_CHEAT` in the DWARF's `CCheat::eCheat` (gta-reversed calls it the faster
  clock); the source uses the DWARF's names.

**Next**

- FAKEMATCH cleanups #217 and #219; the remaining `Code/Core` chunks; the `Events.cpp` near misses.
