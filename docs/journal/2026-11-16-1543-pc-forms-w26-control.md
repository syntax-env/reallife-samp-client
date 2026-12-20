# PC forms wave 26: car control, scripts, roadblocks, pickups

## Done

Every item of #2648, #2669, #2670, #2671, #2689, #2690 and #2695 adopted. Same code on armv7 and arm64 in every
touched object (`llvm-objcopy --strip-debug` before and after: identical), `dwcmp -a --types --inlined --scopes
--loclists` no worse anywhere and better where noted.

- **#2669** `CCarCtrl::PickNextNodeToChaseCar`: `TargetX = CarX; TargetY = CarY;` after `CurrNode` (PC's place), used
  by the orientation arm's `GetATanOfXY`; both adjacency loops count in `ClosestNeighbour` (`++` at our 29, the
  original's 20 plus 9). arm64's DWARF now has the original's TargetX/TargetY ranges (B0/B9, B1/B8). armv7's stays
  without a location for them (see Learned).
- **#2689** `CCarCtrl::PickNextNodeRandomly`: `LANE_WIDTH * (...)` for both lane offsets, one line each in
  `// clang-format off` so the columns are the original's plus 6 throughout (36/39/59/67/78/124); `(1000.0f /
  ActualSpeed) *` for the link time (that statement keeps clang-format's layout).
- **#2695** `CCarCtrl::ChoosePoliceCarModel`: `if (CGeneral::GetRandomTrueFalse()) return 433; return 432;`: the select
  is now on the `return 433` row at the keyword's column, as in the original (2453:4).
- **#2670** `CRunningScript::ProcessCommands1900To1999`: `ItemID = ScriptParams[0];` before the GetExtraInfo, GetNameTag
  and Buy calls: ItemID now has the original's three one-instruction R0 (arm64: W0) ranges.
- **#2671** `CRunningScript::ProcessCommands1200To1299` case 1208: `AmmoTotal = ...m_nAmmoTotal; ScriptParams[1] =
  AmmoTotal;` after the type's store: AmmoTotal gets the original's R1 (arm64: W8) range; the whole object's code is
  unchanged, cross-jumped tails included.
- **#2648** `CRoadBlocks::CreateRoadBlockBetween2Points`: `0.003f * ((((CGeneral::GetRandomNumber()) & 255) - 128.0f))`,
  with PC's `128.0f`, which is Android's too (see Learned): every row of line 942 now matches (+9).
- **#2690** `CPickup::Update`: `CTimer::GetTimeStep() * 0.01f`: the `-=` and the multiply 25 columns apart, as in the
  original.

## Learned

- `x - 128` against `x - 128.0f` (with `x` an `int` from `& 255`): same code, as instcombine folds `sitofp(x) - C` into
  `sitofp(x - C)`, but the conversion then takes the `-`'s column. The original's conversion at the `-` (942:65) is
  the `128.0f`, so the issue's "`- 128` stays an int" was wrong and PC's `128.0f` isn't a PC difference
  (`docs/symptoms/int-subtraction-converted-at-the-operator-column-was-a-float-constant.md`).
- armv7 and an argument copied into a local (`TargetX = CarX`, softfp): placed anywhere after the entry block, ours
  gets no location at all for TargetX/TargetY (the `DBG_VALUE` is gone right after instruction selection; in
  `if.end11` the CVector constructor's inlined `x` takes the same `%CarX` and keeps its own); placed in the entry block
  it gets the argument registers (r1/r5, r2/r6), not the original's D10/D9 from right after the `vmov`s, which look like
  `EmitFuncArgumentDbgValue`'s vreg path (inserted after the def). **Unconfirmed** why ours drops it: next step is a
  debug print in `EmitFuncArgumentDbgValue` (`tools/build-debug-clang.sh`'s tree) for this function.

## Decided

- #2669's assignments go where PC has them (after `CurrNode`): arm64's ranges start at the function's top whatever
  the placement, armv7 gives no location after the entry block either way, and the rows can't place them (5830-5834
  and 5843-5846 both have room).

## Next

- The armv7 TargetX/TargetY location (above).
- `PickNextNodeRandomly`'s 5365-5370 statement has a different line layout in the original (the right-hand side starts
  on 5365, the two CVectors share 5366/5367); only the bracket was in scope here.
