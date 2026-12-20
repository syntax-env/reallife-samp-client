# FAKEMATCH cleanup, final round: Ped, carctrl

Batch: #1319 (Ped.cpp), #808 and #819 (carctrl.cpp). arm64 oracle and the IR (docs/decompiling.md §5). One
FAKEMATCH removed for a natural form; one moved much closer to the evidence (arm64 now matches a natural form); one
characterised further.

## Done

- #808 `CCarCtrl::SetCoordsOfScriptCar`: the `__builtin_expect(bAddOffset, TRUE)` is gone. The original's
  `CAutomobile::PlaceOnRoadProperly` call has no line-table row (a line-0 run from the switch's compares to the branch
  after it), which is what branch folding leaves when it merges two identical call blocks. With `case
  VEHICLE_TYPE_CAR:` and `case VEHICLE_TYPE_TRAILER:` each calling it, armv7 and arm64 match, the DWARF matches
  (`bClearCarOrientation` has no location again, as in the original) and the rows come out as the original's. The rows
  put the bike call 7 lines below the `switch` and `ClearSpaceForMissionEntity` 15 below: CAR, BIKE, TRAILER with a
  blank line between the cases and no `default` fits; CAR, TRAILER, BIKE gives the same code. How it got there: a
  `!prof` sweep of the natural form's optimised IR matched for a skip probability up to 4/32 on the `bAddOffset` test
  and for some switch weights (default 32 against 8 per case, among others); before the register allocator the
  machine IR is the same, so greedy reloads `bClearCarOrientation` at the Teleport call only under other block
  frequencies. The switch weights pointed at the switch's shape. New symptom file
  `docs/symptoms/merged-case-calls-leave-a-line-0-call.md`.
- #819 `GenerateCarCreationCoors2`: arm64 now matches a natural form. The original's line table has no row for
  `CurrentNode = aNodesFoundSoFar[NodesFoundSoFar - 1];` at the loop's top (its first row, 427, is the region test)
  and a free line (559) between the `DistanceAlongRoad +=` and `aNodesFoundSoFar[NodesFoundSoFar++] = NewNode;`
  lines. With `CurrentNode = NewNode;` there and the region test before `FindNodePointer` (the order the DWARF
  wants), arm64 matches (2928/2928; every form before was 2884) and the DWARF's calls match, but armv7 is 12 bytes
  long (2936). The same holds with the FAKEMATCH's order, with the assignment after the store, and with
  `aNodesFoundSoFar[NodesFoundSoFar++] = CurrentNode = NewNode;`. In the IR (armv7), SROA splits CurrentNode into i16
  region/index phis and the index survives as a phi of `lshr`s (one of them NewNode's, which has other users), where
  the original computes `lshr` of the node phi after the test with line 0. Moving that `lshr` into the header or the
  test's successor by hand doesn't give the original either (2948/2956 bytes). FAKEMATCH kept, its comment updated.
- #1319 `PositionAnyPedOutOfCollision`: not solved. A dead `vecDiff = CVector(0.0f, 0.0f, 0.0f);` leaves vecDiff
  without a location (as the original's), so the DWARF can't rule that candidate out either. Ruled out by the DWARF's
  inlined calls: `vecBestPositionCar += CVector(0.0f, 0.0f, bBoxVMax.z);` (an extra `CVector::operator+=`, 564 bytes)
  and `SetPosition(vecBestPosition + CVector(...))` (an extra `operator+`). Declaration orders of the five CVectors
  (natural `SetPosition`): `vecOldPosition, vecPosition, vecDiff` keeps the DWARF's local order and matches arm64 but
  not armv7; the other orders tried change the DWARF's local order.

## Learned

- A call block with no line-table row in a switch is a merged pair of identical calls (see the symptom file); the
  case labels that share a block in a draft may each have had their own call in the original.
- A parameter that the original's DWARF lists with no location and ours gives a register is a hint the value lives
  differently (here `bClearCarOrientation`, reloaded at its use in the original).

## Next

- #819: what makes the original's armv7 IR carry CurrentNode as one i32 phi (and the index as a line-0 `lshr`) where
  ours has i16 slice phis, with `CurrentNode = NewNode;` at the loop's end (arm64 already matches that form).
- #1319: a temporary the line table allows (lines 1437 and 1439 have no rows); arm64 doesn't tell the candidates apart.
