# 2026-11-02: FAKEMATCH cleanup, round 2, batch R6 (World, roadblocks, ControllerConfig, Population, pathfind, Frontend)

## Done

Six older issues (#639, #662, #678, #690, #697, #702). `make` identical throughout; three FAKEMATCH markers gone, two
narrowed.

- **#639** `CWorld::TestSphereAgainstSectorList`: the line table's columns (`&&` at 30 and 61 on line 4480, the camera
  test at 34 on 4481, the final branch at the condition's start, the body at four tabs) say one condition
  `pEntity != pException && GetUsesCollision() && !(bCam && CameraToIgnoreThisObject())` nested in the scan-code `if`;
  the draft had the camera test as a separate `if ... continue` and the body at the loop's depth. Written so, the
  loop came out 4 bytes shorter: LoopSimplify puts the backedge block after the header's oldest in-loop predecessor,
  which is the inner `if`'s false edge only with an `else continue;` on it (through `pEntity`'s lifetime cleanup and
  jump threading). Same mechanism as `TidyUpGarageClose`'s `continue`; the original has spare lines after the block.
  Marker removed, comment kept.
- **#690** `CLoadedCarGroup::PickRandomCar`: the `memset`'s row has an `=`'s column (5107:22): the original fills
  the array with a loop (`for (C = 0; C < 23; C++) aNormalMembers[C] = -1;`) that LoopIdiom turns into the memset
  after the first LoopSimplify, and with it the `else` keeps the layout. `TotalFreq = 0` moved to its declaration
  (neither arm has a line for it). The retry loop now follows the DWARF too: `C` is its counter (location `=0 r9`),
  `Member`/`MI`/`FreqRandom` are declared in its block (lines 5138-5139), and the member pick is an `if`/`else`
  (column 8 at 5154). `dwcmp --loclists --scopes` clean.
- **#678** `CControllerConfigManager::GetActionType`: the groups now follow `DeleteMatchingActionInitiators`' own
  case order (THIRD, IN_CAR, IN_CAR_THIRD, FIRST_THIRD, COMMON), after one `case ...: return NO_ACTION_TYPE;`:
  SimplifyCFG drops it like an empty label, moving COMMON's last case to the front. The label's value is unknowable
  (`NUM_OF_1STPERSON_ACTIONS` stands in). Bytes and relocation order checked.
- **#702** `CMenuManager::ProcessFileActions`: `else if (CGame::bMissionPackGame && !found_pack)` matches with a
  plain truth test; the pool order follows the found_pack operand (`!found_pack` second), not the `!= 0`.
- **#662** `CRoadBlocks::CreateRoadBlockBetween2Points`: one loop of five now (no hand-peeled iteration), with an
  invented stop test after the arms (`if (NumCars == Num) break;`) instead of breaks in them, so InstCombine can't
  fold the two `Gap` subtractions before the unroll. Num's location list now agrees with the original's. Still a
  FAKEMATCH: the original's vsubs in iterations 1-4 have line 0 (merged after the unroll), ours don't.
- **#697** `CPathFind::CheckGrid`: nothing new; the body is undecidable from the binary (note on the issue).

## Learned

- A row with an `=`'s column on a `memset` call is a loop the compiler made into a memset; the loop matters for
  block layout until LoopIdiom runs (`docs/symptoms/init-loop-the-compiler-made-a-memset.md`).
- `case V: return <default's value>;` works like an empty label for reordering the case list
  (`docs/symptoms/case-returning-the-default-value-works-as-an-empty-label.md`).
- A `continue` inside a loop body with a local goes through the local's lifetime cleanup; jump threading then sets
  the header's predecessor order, which places LoopSimplify's backedge block
  (`docs/symptoms/loop-latch-after-the-first-test-from-an-else-continue.md`).
- `-mllvm -print-after-all`'s `; preds =` comments list the predecessors in use-list order (newest first): enough to
  see where LoopSimplify's backedge block will go.
- Variants of a `src/` file compile from a copy of the tree under `build/` (the scratch path is too long for
  `clang.exe` under wine: includes stop resolving).

## Next

- #662: find what blocks the fold before the unroll but lets it happen after it in iterations 1-4
  (`docs/symptoms/stop-test-after-the-arms-keeps-unrolled-subtractions-apart.md`).
- #697: close as undecidable or keep the invented check (maintainer's call).
