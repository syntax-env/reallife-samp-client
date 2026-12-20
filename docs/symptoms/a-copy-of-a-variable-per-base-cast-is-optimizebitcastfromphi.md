# One loop-carried copy of a variable per base-class cast

Family: 4.9

**Symptom:** a pointer local lives in several registers or stack slots at once. Each copy has its own zero at the
start, its own move or select at every assignment and exactly one use, always a call of a base-class method, and the
DWARF has one variable. Only the copy the code tests is reset to null on the path that tested it. Copies written in
the source match on one build and not on the other, and no declaration order fixes it.

**Try:** assign the variable from a value of the base's type: `pEntity = (CEntity *)pNode->GetPtr(); pVehicle =
(CVehicle *)pEntity; ... pCar = (CAutomobile *)pEntity;`, not `pCar = (CAutomobile *)pVehicle;`
(`CPed::MakeTyresMuddySectorList`, #1909: both builds, no copies). The first InstCombine reaches the cases before the
`if`'s arm that assigns, so that arm's cast still reads `bitcast CEntity* to CAutomobile*`. `optimizeBitCastFromPhi`
then fires on each `bitcast pCar to CEntity*` and rebuilds the whole phi web for it, one web per cast; later SSA
cleanups can't merge cyclic webs, and GVN's null propagation only reaches the one that's tested. It has to happen
before the first SimplifyCFG, which folds the arm into a `select` the function gives up on. The phis' order (newest
first) gave it away: cases last to first, then the tested variable. Evidence on the way: a declared `pEntity` with no
location and an inlined `this` with none (`dwcmp --inlined`) are the dead `bitcast` a location was attached to.
