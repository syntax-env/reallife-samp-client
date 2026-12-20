# 2026-10-30: Population.cpp, bool polarity and seven more matches (#161)

## Done

- `wip/Code/Peds/Population.cpp` went from 70 to 78 of 84 functions matching. `make` is identical. The new
  matches:
  - `PickRandomCar`: the plain-cars branch is a second `if (bOnlyPickNormalCars == false)` instead of an `else`
    (FAKEMATCH, cleanup issue #690).
  - `PickRiotRoadBlockCar`: written with the DWARF's block locals (`StartGang`, `GangToTry`, `MI` declared in each
    loop body). The first loop then stays a loop, as in the original, instead of being fully unrolled.
  - `AddPedInCar`: `if (bDriver && DriverMI >= 0 && ...)`, as the first `&&`'s column (14) says. The cop cases go
    in the switch with the plain cop cars first (see the case order below).
  - `GeneratePedsAtAttractors`: `if (!bInPoliceStation || CGeneral::GetRandomNumberInRange(0, 100) > 70 ||
    !PedMICanBeCreatedAtThisAttractor(...)) { civilian } else { MI = cop; decisionMaker = 1; }`. Every column of
    line 4781 fits it.
  - `ConvertAllObjectsToDummyObjects`: `pObj` is declared before `i`, at function scope (DWARF lines 968/969).
    That gives the original's predicated call.
  - `ChooseCivilianCoupleOccupations`: a semantic fix. When the female occupation is negative, the original sets
    both occupations to -1. Written `if (iPedFemaleOccupation < 0) { both = -1 } else { skater checks }`, which
    fills the 5-line gap before `pMaleModelInfo` (2571).
  - `ChooseCivilianOccupationForVehicle`: written with `IsMale(MI)`, a `GetModelInfo` call for each test and the
    DWARF's `bIdenticalPedInCar` and passenger loop `P`.
  - `Update`: its tail-call offset now comes out right.
- `ChooseCivilianOccupation` is now the original's size, from the DWARF's function-scope locals and a fresh
  `GetModelInfo` (or `IsMale`/`IsFemale`) in each test. Two ordering details are left (see the file's first
  comment).

## Learned

- **Bool test polarity is the IR block order.** With the true successor next, SelectionDAG inverts the branch with
  an `xor`, which gives `cmp #1; bne`. Otherwise the test stays `cmp #0`, and block placement turns it into `cbz`.
  Moving blocks in the IR (number the values, then `tools/cc.sh --c f.ll f.o -Xclang -disable-llvm-passes`) shows
  which order the original had before you look for a source shape. An `else` that starts at a loop header gets
  its LoopSimplify preheader placed right after the test (`placeSplitBlockCarefully`), so the else block comes
  next. Symptom: `docs/symptoms/bool-test-polarity-follows-ir-block-order.md`.
- The backend runs its own SimplifyCFG, so splitting an `or` of two conditions back into two branches in the IR
  does nothing: it is merged again.
- `cmp.w #-1; bgt`/`ble` against our `cmp #0; bge`/`blt` comes from the same mechanism. An inverted
  `setle x, -1` is canonicalised to `setlt x, 0`, while a `setgt` that machine block placement reverses keeps -1.
- Values set before a jump table belong to the first case in the source. Symptom:
  `docs/symptoms/case-hoisted-before-jump-table-is-the-first-case.md`.
- In `ChooseCivilianOccupation`, swapping the operands of the `or` SimplifyCFG builds for `HasModelLoaded` and
  `MI != AvoidThisOccupation` fixes their order. No source variant tried gives that order.
- `TestSafeForRealObject`'s original loads the bound radius twice and keeps both. Unsolved; symptom:
  `docs/symptoms/two-loads-of-one-field-mean-different-access-paths.md`.

## Next

- Left in the unit: `AddToPopulation`, `CreateWaitingCoppers`, `ManagePed`, `TestSafeForRealObject` and
  `ChooseCivilianOccupation` (same size, details in the first comment). `Update` follows the others' sizes.
- `ChooseCivilianOccupation`: by the columns, lines 2471 and 2474 are at the same tab depth. So the tests after
  2471 may not be nested in its body, and the function may be written with `continue`s or some other shape.
