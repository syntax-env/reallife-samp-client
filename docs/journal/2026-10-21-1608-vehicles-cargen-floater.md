# 2026-10-23: Code/Vehicles cargen from source, Floater in wip (#187)

**Done**

- `src/Code/Vehicles/cargen.cpp` (17/17): the car generators and the special-plate handler, with `cargen.h`'s
  inline accessors (`GetX`, `SetRot`, ...) and friends between `CCarGenerator` and `CTheCarGenerators` (the DWARF
  has the arrays private but each class reaches into the other).
- `wip/Code/Vehicles/Floater.cpp`: 10 of 11 (the file's first comment). `cBuoyancy` gets its private methods in
  `Floater.h` and no user-declared constructor: the static init zeroes only the `CMatrix` member, the implicit one.
- `CPool::GetAt` nests its body under `if (index >= 0)` (`Pool.h`); the build stays identical.
- Header additions: `CCarCtrl::NumParkedCars` and `SetUpDriverAndPassengersForVehicle`, `CLoadedCarGroup` and
  `CPopulation::m_AppropriateLoadedCars`/`AddPed`, `CTrain`'s constructor.

**Learned**

- Four new symptoms in `docs/symptoms/`: `negative-case-first-compares-minus-one`,
  `float-test-first-keeps-repeated-int-tests`, `member-read-first-then-conditional-overwrite` and
  `bitfield-assignments-merge-order`.
- `cBuoyancy::ProcessBuoyancyBoat`'s switch on the model only matched its jump table with the cases in the order
  speed boats, dinghies, sail boat, default (`docs/symptoms/switch-case-order-block-layout.md`).
- `MellowNormal` sits at the function's scope in the DWARF though it's used in the loop; written as a `static const`
  local (**unconfirmed**: a plain local gives the same code; check where clang scopes a static local's DWARF entry).

**Next**

- Floater's `ProcessBuoyancyBoat` (register allocation of one copied vector argument).
- #187 is otherwise done; next chunk.
