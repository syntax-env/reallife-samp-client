# Two spellings of one value merge into line-0 rows

Family: 4.11

**Symptom:** the bytes match, but where the original has an inline helper's rows (`Vector.h:57:14`, `58:11` for
`CVector::FromSubtract`), ours has a run of `Placeable.h:0` (or another line-0) rows over the same instructions,
and `dwcmp` reports the helper as `calls-missing` even after the draft spells it out at that site. The function
computes the same value at two sites (two branches each taking `vAmbulancePos - m_vTarget`), and the compiler
merges them into one copy.

**Try:** spell both sites the same way. With `CVector vDiff = a - b;` at one and `vDiff.FromSubtract(a, b);` at
the other, the merged instructions come from two different inline call chains and lose their line; with
`FromSubtract` at both, they keep the helper's rows as the original's do. `CTaskComplexMedicTreatInjuredPed::
ControlSubTask` (TaskEmergencyServices.cpp, lines 605-606 and 702-703): 13 rows that disagreed went to 6, and the
`calls-missing` went away. When `calls-missing` survives a rewrite, look for a second site of the same expression.
