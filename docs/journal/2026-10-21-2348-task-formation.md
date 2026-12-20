# Code/Task/TaskAllocator: formation from source (part of #182)

## Done

- `src/Code/Task/TaskAllocator/formation.cpp`: 21 of 23 functions match.
  - `CPedList::BuildListOfPedsOfPedType` and `CFormation::GenerateGatherDestinations_AroundCar` are the same size
    and go in `config/nonmatching.csv`.
  - In `BuildListOfPedsOfPedType`, the inlined `AddMember`'s count test is inverted.
  - In `GenerateGatherDestinations_AroundCar`, two registers are swapped.
- `formation.h`: `CPedList`'s constructor and destructor are inline (`{ Empty(); }`, `{}`), since the lists' static
  initialiser inlines `Empty`.
- `taskallocator.cpp`, the chunk's second unit, isn't done yet.

## Learned

- Two new symptoms:
  - `docs/symptoms/float-select-vmin-declaration-order.md`.
  - `docs/symptoms/temporaries-stack-order-named-locals.md`.
- `CFormation::FindCoverPoints` passes `FindCoverPointsBehindBox` an uninitialised `pBoxOffset`. Its stack slot is
  never written, and `formation.cpp` keeps it uninitialised.
- `CFormation::ReturnDestinationForPed` loops over 24 peds, while `m_aFinalPedLinkToDestinations` has only 8
  entries. `DistributeDestinations` resets 7 entries of `m_aPedLinkToDestinations`, while the other functions reset
  8. Both are the original's behaviour.
- `DistributeDestinations`' outer loop over `StartPed` never uses `StartPed`.

## Next

- `taskallocator.cpp` for #182.
