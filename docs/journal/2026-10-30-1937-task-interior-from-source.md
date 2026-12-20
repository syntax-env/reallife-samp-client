# 2026-10-30: TaskInterior.cpp from source (#176 closed)

Closer pass on #176 (Code/Task 12/18). TaskFlee already built from `src/`; `TaskInterior.cpp` was a `wip/` draft at
98/101 and now builds from `src/` with all 102 functions matching (`make` identical, nothing in
`config/nonmatching.csv`).

Done:
- `CTaskInteriorBeInHouse::GetInfoForPedToUse` (312 against 316 bytes): the DWARF gives `probInChair` a single
  `DW_AT_const_value` (10) and `probInBed` the selected register, so the gang test only sets `probInBed = 0` (bed 90,
  chair 10, sink 0). The later tests are `m_pCurrInteriorInfo == NULL && randNum < ...`, member first: that keeps
  the original's repeated `cmp r4, #0x63` (the original loads the member before the compare). The second threshold
  is written `100 - probAtSink` and the third `100`; both fold to 100, so the exact spelling is **unconfirmed**
  (any spelling that folds to 100 there gives the same code).
- `CTaskInteriorLieInBed::ProcessPed` and `CTaskInteriorSitAtDesk::ProcessPed`: the `movs r6, #0` of the early
  `return false` paths. The line table puts the anim-start code before the anim-update code, so the source is
  `if (m_pAnim == NULL) { if (!AreAnimsLoaded(n)) return false; ... } else { ... }`; both match with it.

Learned (symptom files): `docs/symptoms/load-first-and-keeps-a-repeated-range-test.md`,
`docs/symptoms/null-branch-first-gives-own-return-copies.md`.

Next: nothing left in #176.
