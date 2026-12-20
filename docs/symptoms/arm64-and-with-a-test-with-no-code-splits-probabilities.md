# A `&&` whose second test has no code: the branch probabilities of a split `and` move a block on arm64

Family: 4.2

**Symptom:** every instruction matches but one block sits elsewhere (same size). `-debug-only=block-placement` shows it
picked from the worklist on frequency (`-> 0.0930 (freq)`), so a weight on the right branch gives the original's
bytes: a sweep of `!prof` on each `br i1` of the function, over `tools/irfunc.py`'s output, finds which branches can
do it. BPI's own heuristics can't produce those probabilities (only 50, 37.5 or 62.5%). The line table can also show
it: the `&&`'s column is too far along for the operand that's tested first in the code, and the second test's `cmp`
has no row.

**Try:** swap the `&&`'s operands. When the right operand is a value already computed (`pAnim`, tested earlier), its
block has no code, so SimplifyCFG folds the two tests into `and i1 %pAnim, %bike` and the DAG builder emits two
branches with the probabilities it derives for a 50/50 branch, 75% and 66.7%, with the operand that has no code first
and the other's load sunk after it. `CTaskUtilityLineUpPedWithCar::ProcessPed` (#1895): `if (pVehicle->
GetBaseVehicleType() == VEHICLE_TYPE_BIKE && pAnim && ...)`, not `pAnim && ... BIKE`: the same code on both
architectures but for the probabilities (`&&` at column 56 fits). Setting `!prof` 3:1 and 2:1 on the two branches found
it; those numbers are what the `and` gives.
