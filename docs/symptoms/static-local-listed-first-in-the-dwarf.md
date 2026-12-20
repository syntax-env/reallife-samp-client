# A static local is listed first in the DWARF, and assigning it changes the code

Family: 4.11

**Symptom:** `tools/locals.py` shows a function-scope local with no location (`[no location]`) as `#1`-`#4`, the
first entries of the subprogram's listing. Optimised-out locals come last instead (`RenderFogEffect`'s `EndPoint`,
`#20`). On arm64, a loop elsewhere in the function picks other registers, which looks like a phi order problem.

**Try:** the first entries are function-scope `static` locals: their DIEs are made when the module's globals are,
before the function's variables. `CAutomobile::ProcessControl` lists `fThrust`, `fDoSpeepSteerFrac` and both
`HYDRAULIC_Y_ROTATION_*` there, so the original's are statics, not plain locals. Whether the code stores to the
static still matters. A stored and reloaded static (`fThrust = Calc(...); fDriveForce = fThrust / mass;`) keeps a
store to its global through the early per-function passes (the first SimplifyCFG, SROA and EarlyCSE) until the
module pipeline's first GlobalOpt removes it (`-print-after-all`: there after IPSCCP, gone after GlobalOpt), and on
arm64 that changed `ProcessControl`'s wheel-loop registers. The columns gave the original's spelling: the call at 5573:42
and the `vdiv` at 5574:16, the mass's load at 19, fit `fDriveForce = pHandling->Transmission.Calculate...(...);` then
`fDriveForce /= m_fMassMultiplier;` at three tabs. The static is only declared, and both builds match without the
`FakeRefUse` stand-in (#2066). A `vdiv` or `vmul` on the column of a statement's operator, with its operand three
columns later, is a compound assignment.

**The DIE itself says which it is:** a static's attributes come in a global's order (`DW_AT_name`, `DW_AT_type`,
`DW_AT_decl_file`, `DW_AT_decl_line`), an automatic local's in a local's (`DW_AT_name`, `DW_AT_decl_file`,
`DW_AT_decl_line`, `DW_AT_type`), and `llvm-dwarfdump --name=X` shows it even when the global is gone and neither has
a location. `CMenuManager::DrawBackground`'s `backgroundToDraw` is a static with no symbol: the optimiser deleted it
(#1106). `tools/graft.py` hides a wrong storage class, so compare with the raw `build/cc/` object. A static with no
guard variable in `.symtab` had a constant initialiser.

**Its scope is always the function:** a static declared in a nested block still has the function as its DWARF
scope, so `tools/dwcmp.py --scopes` reports a plain local there as `scope!` against `depth 0 (function)` with no
location. `CObject::SpecialEntityCalcCollisionSteps`' `TEST_STEALABLE_SPEED_LIMIT_MULT` and `PreRender`'s `scale`
were `static float` in their blocks (#1614).
