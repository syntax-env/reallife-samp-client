# 2026-10-30: Code/Control roadblocks from source (#97)

## Done

- `roadblocks.cpp` moved from `wip/` to `src/Code/Control/`: all 9 functions match and the linked library is
  byte-identical. `ClearScriptRoadBlocks` was `inline` in the draft, so it was never emitted (the link came out 80
  bytes short); as a plain definition it is emitted after `Init`, as in the original, and `Init` still inlines it.
- One FAKEMATCH, with cleanup issue #662: `CreateRoadBlockBetween2Points`'s car-counting loop has its fifth
  iteration peeled by hand.

## Learned

- `CreateRoadBlockBetween2Points`:
  - The second `if (bGangRoadBlock || ModelIndex == 433)` (which car gets `PedsPositionForRoadBlock = 2` and open
    doors) was a misreading: the original tests `aCarsFacingPlayer[Num]` (`cmp r5, #0` on the facing byte the loop
    latch shifted into r5). This semantic fix alone took the function from 0.88 to 0.99 of its instructions aligned.
  - The inlined subroutines' call lines gave the statement order: `Diff` (600), `Width = Diff.Magnitude()` (602),
    `Center` (603) before `DiffUnit`; `TowardPlayerUnit *= -1.0f` on the `if` line (611); `BoxMinTrans += ...` as
    separate statements (`_ZN7CVectorpLERKS_` at 766 and 769). Computing `Width` at the top fixed the `Diff`
    registers.
  - The line table's columns (tab indentation) showed the matrix rows written as members on one line,
    `OurMat.xx = TowardPlayerUnit.y; OurMat.yx = -TowardPlayerUnit.x; OurMat.zx = 0.0f;` (the `=` at columns 14,
    46 and 79), and chained assignments (`AutoPilot.CruiseSpeed = AutoPilot.ActualSpeed = 0`;
    `docs/symptoms/chained-assignment-store-order.md`).
  - `DotProduct(pNewCar->GetMatrix().GetRight(), pNewCar->GetPosition() - FindPlayerCoors(-1))`: with `GetMatrix()`
    first, its `m_pMat` load is shared with `GetPosition()`'s before the call instead of reloaded after it.
  - The first loop keeps the remaining width in `Gap` (`Gap /= NumCars + 1` at line 693) with `NumCars++` per car;
    the DWARF's variable order (first `DBG_VALUE`s) then matches the original's. The two `RandomRot` computations
    are if/else pairs (the merged `rand` keeps one branch's line, the multiplication has no line).
  - The last unrolled iteration's two `Gap` subtractions: `docs/symptoms/unrolled-loop-last-iteration-merged-subtraction.md`.
- `GetRoadBlockNodeInfo`: the road vector is `pLink2 - pLink1` (the draft had the opposite sign; the code order of
  the loads shows it).
- `GenerateRoadBlockPedsForCar`: `copType` has no initialiser (`docs/symptoms/switch-defaults-spilled-in-compare-blocks.md`);
  the cop ped is `if (copType == COPTYPE_NORMAL || HasModelLoaded(modelId)) { new CCopPed(copType); if (copType ==
  COPTYPE_NORMAL) pistol; }` (`docs/symptoms/value-retested-after-constructor-call.md`); the gang weapon's second
  choice is nested, `else if (SecondWeapon) { if (RandomInt >= 50) ... }`.

## Next

- Chunk #97 has no units left. #662 (the peeled loop) is open for anyone.
