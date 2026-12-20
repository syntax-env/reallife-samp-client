# CVector temporaries change a loop's phi order on arm64 only

Family: 4.5

**Symptom:** arm64 only: a loop with two "best so far" floats loads their initial constants in the other order in the
preheader (`1000.0` before `-1000.0`) and copies them back in the other order where they're updated (`mov v9, v1;
mov v8, v0`); everything else matches, and armv7 matches. Reversing both blocks' phis in the optimised arm64 IR gives
the original, but declaring the floats the other way round breaks armv7 (and contradicts the DWARF's declaration
lines), so the original's IR order differs between the two architectures.

**Why:** the phis come from the first SROA's mem2reg order, which depends on which allocas it promotes. A function
returning a `CVector` by value (an inlined `operator-`) returns it in registers on arm64 (a homogeneous float
aggregate) and through memory (`sret`) on armv7. Used as `(a - b).x`, the arm64 temporary is only stored and loaded,
so the first SROA promotes it with the scalars and the floats' phis come out the other way round; on armv7 the
temporary escapes into the call and nothing changes. `tools/m2rorder.py`'s "phis after SROA" (with `GTASA_ARCH`)
shows the real order per architecture; its simulated order doesn't model the temporaries.

**Try:** where the code reuses one subtraction for several components, write each use as a member of the vector
expression rather than as a difference of members. `CTaskSimpleFight::ChooseAttackPlayer` (TaskAttack.cpp, line
1630): `CMaths::ATan2(-(ppClosePeds[i]->GetPosition() - pPed->GetPosition()).x, (ppClosePeds[i]->GetPosition() -
pPed->GetPosition()).y)` matched both builds (the inlined copies are CSE'd with line 1628's, so the DWARF lists no
call for them).
