# 2026-10-31: train and Planes with the debug compiler (chunks #191, #189)

**Done:**
- `wip/Code/Vehicles/train.cpp` 46/53 to 50/53: `ReadAndInterpretTrackFile`, `CreateMissionTrain`,
  `AddNearbyPedAsRandomPassenger` and `DoTrainGenerationAndRemoval` match.
- `wip/Code/Vehicles/Planes.cpp` stays 34/38; `DoPlaneGenerationAndRemoval` from 12 bytes long (idiff 0.91) to
  4 bytes short with every instruction aligned (0.999), one tail merge left.
- A logic fix: `DoTrainGenerationAndRemoval`'s distance to (2222, -1750) is compared with 300.0, not 220.0 (the
  literal pool had one entry less).

**Learned:**
- `tools/dwcmp.py` first: every train function it flagged had a shape the DWARF settles. Locals declared where the
  DWARF says (X/Y/Z/Station after the inner loop fixed a `cmp`/`bne` against `cbnz`:
  `docs/symptoms/cmp-bne-from-locals-declared-after-an-inner-loop.md`), inlined calls the draft lacked (a `pTask`
  local, `vDiff.z = 0` with `MagnitudeSqr`, `-=`/`+=` instead of `+`/`-`, `CModelInfo::GetColModel(int)`,
  `CVector(GetCoorsX(), GetCoorsY(), GetCoorsZ())` where the draft had a `GetCoors()` the original never had).
- The line table's statement order rebuilt `DoTrainGenerationAndRemoval`: a `switch (GenTrain_Status)` (column 10 is
  the operand; the dispatch compare apparently takes the `case` label's column, 3) with case 0 before case 1, the second
  `pCarriages` and `DeterministicTrainConfig` declared in nested blocks, `GenTrain_GenerationNode--`/`++` statements
  (their columns are the `--`/`++`). `DoPlaneGenerationAndRemoval` likewise: case 0's early exit is the `else` of the
  generation code (line 2105 after 2053), the 520 test after the big-plane if/else.
- Columns told spellings apart: `if (!pPreviousTrain)` (compare at the condition's start, column 7) instead of
  `== NULL` gave `CreateMissionTrain`'s threading (`docs/symptoms/not-pointer-instead-of-eq-null-for-threading.md`);
  `GetBoundBoxMax().y` fits line 2329's columns where `GetBoundBox().m_vecMax.y` is 6 too long; the side test
  `(iSide == 0 && fPedDist > 0) || (iSide != 0 && fPedDist < 0)` fits columns 19/31/63 (and gave the original's
  branchless select).
- IR surgery on the phis (swap two lines of a loop header, compile with `-Xclang -disable-llvm-passes`) proved
  `CreateMissionTrain`'s last difference was the phi order; `tools/m2rorder.py` then pointed to the population, and
  `CTrain *pNewTrain, *pPreviousTrain = NULL;` (same line 2296) gives it.
- `-debug-only=stackcoloring` explains swapped stack slots across branches: the merge order follows the alloca order
  (`docs/symptoms/stack-slots-shared-by-same-line-declaration-order.md`). `-debug-only=branchfolding` showed the
  Planes tail merge comes from the "fall-through into the common successor" rule.
- The DWARF's type of `TrainConfigs` is `Int32[16][16]`: not const (it goes to `.data`).

**Next:** `CTrain::ProcessControl` (dwcmp's list of missing and extra inlined calls is the plan),
`FindPositionOnTrackFromCoors` (register allocation: `this` spilled at entry), `DoPlaneGenerationAndRemoval`'s tail
merge (which block falls into the switch's exit), `ProcessControlInputs`' yaw macro (see the draft's comment for the
IR-level difference), then `ProcessFlyingCarStuff` and `PreRender`.
