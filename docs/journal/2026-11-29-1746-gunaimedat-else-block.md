# 2026-11-29: #2716, CEventGunAimedAt::TakesPriorityOver in PC's form with libGTASA's block

**Done:** `CEventGunAimedAt::TakesPriorityOver` (`src/Code/Event/Events.cpp`) takes PC's three returns and `||`
chain, with the declaration and the type test in an `else` block after the early return. `make` and
`make ARCH=arm64` identical; `dwcmp -a --loclists --inlined --types --scopes --frame` is `OK` on both targets (PC's
flat form gave `scope! iOtherEventType`, `blocks-missing:1`), and the rows have the `||` column where main's
`switch` had the keyword.

**Learned:**
- The original's columns put `iOtherEventType` one indent deeper than `pOtherEventSource`: 5604:47 against 5614:41
  for the two `otherEvent.Get...()` calls, whose texts before the call differ by 7 characters
  (`const CEntity *pOtherEventSource` against `const int iOtherEventType`), and the type test's first `||` (5615:50)
  is at depth 3 (three tabs, `if(`, `CEventTypes::EVENT_DAMAGE `), while the source test (5605:6, `if(` at two tabs)
  is at depth 2. So the declaration was in a block of its own inside the player block, as the DWARF's nested lexical
  block from +0x22 says. PC's flat text (early return, then the declaration in the player block) has neither.
- `else { ... }` after the early return (or around the rest including the second return) gives the block, the
  rows and the one inlined `CEvent::TakesPriorityOver` record (the last return's) on both targets, and keeps PC's
  three returns. The two placements of the second return can't be told apart here; PC's bytes under cl 13 with the
  `else` are **unconfirmed** (check with PC's build of `Events.cpp`).

**Next:** PC could take the same `else` block (Almamu/gtasa-pc-matching), if its bytes stay the same.
