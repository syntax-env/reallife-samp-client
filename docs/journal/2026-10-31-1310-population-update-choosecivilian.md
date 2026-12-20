# 2026-10-31: Population.cpp 81/84 (Update and ChooseCivilianOccupation match)

**Done (chunk #161, `wip/Code/Peds/Population.cpp`, 79 → 81 of 84):**

- `CPopulation::Update`: the original's lines 350-353 left no code, but `MoveCarsAndPedsOutOfAbandonedZones` (an
  empty function) sits between `RemovePedsIfThePoolGetsFull` and `GeneratePedsAtStartOfGame` in `.text`, the order
  Update first references them in. A plain call after `RemovePedsIfThePoolGetsFull()` is inlined away and places the
  function there (the 4.10 row for `CPostEffects::Grain`). With the call, the `CGame::currArea ? 7 : -1` argument
  came out with the other select polarity; the line table has the ternary's compare at column 7 and the load at 8,
  a `!` in front: `!CGame::currArea ? -1 : 7` matches. Why the inlined-away call flips the polarity isn't known.
- `ChooseCivilianOccupation`: the compare of `AvoidThisOccupation` has the `if`'s condition-start column (8),
  which makes it the condition's last leaf, and the inlined `GetModelInfo` for the usage test has the same call line
  (2471): `MI >= 0 && HasModelLoaded(MI) && GetModelInfo(MI)->GetNumRefs() == Usage && MI != AvoidThisOccupation`
  matches (`docs/symptoms/if-condition-last-leaf-at-the-condition-start.md`).
- `TestSafeForRealObject`'s radius now comes from `pDummy->GetBoundRadius()` (the DWARF inlines
  CEntity::GetBoundRadius at line 1118); same size as before.

**Learned:**
- `TestSafeForRealObject`: GVN merges the two loads of the bound radius in ours; changing
  `-memdep-block-scan-limit` never gives the original's shape (two loads, both before GetBoundCentre). Not solved.
- `AddToPopulation`: the two `mov #-1` are the couple occupations' phi copies on the cop path, which jumps into code
  that jump threading copied from line 1461 (the ped-type-is-cop test); the DWARF's local order puts
  NewPedMale/FemaleOccupation after PlayerForGeneration, iter, lookAhead and bIsSecurityGuard though the stores of
  -1 are at their declaration lines (1210/1211). Not solved.

**Next:** ManagePed (the second GetIsOnScreen test and bRemovePed kept as a value), the two above.
