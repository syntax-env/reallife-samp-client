# Population.cpp: function order, CreateWaitingCoppers, AddToPopulation's logic (chunk #161)

## Done

- Put `wip/Code/Peds/Population.cpp`'s definitions in the original's source order (from the line table's first
  line of each function: AddToPopulation after TestSafeForRealObject, RemovePed and ChoosePolicePedOccupation after
  AddDeadPedInFrontOfCar, ChooseGangOccupation before AddPedInCar).
- Two references the original's function order shows: AddToPopulation sets the cop occupation with
  `ChoosePolicePedOccupation()` (it returns 0, `COPTYPE_NORMAL`; it is the first function AddToPopulation's body
  refers to in the original), and FindNumberOfPedsWeCanPlaceOnBenches multiplies by
  `CPopulation::FindPedMultiplierMotorway()` (returns 1.0f): line 859's columns (21 for the first operand, 98 for
  the second `*`, 18 for `*=`) fit `MaxNumCivilians *= CPopulation::PedDensityMultiplier *
  CPopulation::FindPedMultiplierMotorway() * CPopulation::FindPedDensityMultiplierCullZone();` exactly.
- Our function order now equals the original's except MoveCarsAndPedsOutOfAbandonedZones (see below).
- CreateWaitingCoppers matches: `NumberCopPeds` and `NumberCopCars` are initialised to 0 at their declarations and
  the switch has no `default:` (that was the whole register allocation difference).
- AddToPopulation (helper agent): the original's size, idiff 0.58 -> 0.999. Logic fixes from the binary and the
  DWARF: the hit-peds loop runs when IsPositionClearForPed returns true (the draft had `!= true`); `bIsSunbather` and
  `bCreateBeachToys` had swapped roles; the towel's height is the vertical line's hit point + 0.04 (not the ped's
  position + 0.04); the dealer and Grove-zone checks clear `bGoAhead` instead of returning.
  `CPedGroupPlacer::ComputeRandomisedGangSize` is `CGeneral::GetRandomNumberInRange(ms_minGangSize,
  ms_maxGangSize)` (what its DWARF inlines). The unrotated loop needed an exit test after SetClumpAlpha that no
  source line shows (commented as a guess in the function).
- ChooseCivilianOccupation: conditions nested as the line table shows (idiff 0.97 -> 0.99).
- 78/84 matching before, 79/84 after.

## Learned

- MoveCarsAndPedsOutOfAbandonedZones sits right after RemovePedsIfThePoolGetsFull in the original: Update refers
  to it in lines 350-353, which left no code, and nothing in the library calls it (no PLT slot). The form of that
  dead reference isn't known (a constant-false `if` isn't emitted at all by clang, so it's something the optimiser
  removes). Until it's found, Update's tail call to GeneratePedsAtStartOfGame can't line up.
