# A Serialize's slot at the function's scope is an early return

Family: 4.11

**Symptom:** `tools/dwcmp.py --scopes` on an inline `Serialize()` reports `scope! slot: original depth 0
(function)` against ours at depth 1, with `block extra` for ours. The draft writes the body as `if (GetTaskType() ==
T) { { int slot = GettPool...Ref(...); ... } ... } else ClassSerializeError(T, GetTaskType());`. The bytes match
either way (the error call is placed last in both).

**Try:** test the type first and return: `if (GetTaskType() != T) { ClassSerializeError(T, GetTaskType());
return; }`, then the saves at the function's level, `int slot = ...;` unbraced. Seven of `TaskCar.h`'s
`Serialize`s (`CTaskComplexLeaveCar`, `CTaskSimpleCarDrive`, `CTaskComplexCarDriveMission` and others) took no
other change; several headers (`TaskAttack.h`, `TaskGoTo.h`, `TaskBasic.h`) already had this form. The original's
error call shares the first save's line (`TaskCar.h:858`), so the test is probably part of a macro there
(**unconfirmed**: no macro name is in the DWARF).
