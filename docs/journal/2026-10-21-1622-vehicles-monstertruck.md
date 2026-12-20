# 2026-10-23: Code/Vehicles MonsterTruck from source (#188)

**Done**

- `src/Code/Vehicles/MonsterTruck.cpp` (24/25, with `MonsterTruck.h`'s virtuals and inline `SetUpWheelColModel` and
  `BurstTyre`); `ProcessEntityCollision` is the same size and taken from the original (`config/nonmatching.csv`).

**Learned**

- `docs/symptoms/bitfield-set-before-neighbour-store-hoists-load.md`.
- The monster truck's suspension code is CAutomobile's with disks instead of lines; `CTrailer`'s decompiled
  `ProcessEntityCollision` was a good template (`m_aWheelSuspensionHeights` stands in for the ratios).
- The DWARF puts `MONSTER_TRUCK_CAP_RATIOS` and the two `MONSTER_TRUCK_WHEEL_*_MULT` constants at the function's scope;
  written as `static const` locals, like `MellowNormal` (**unconfirmed**, same code either way).

**Next**

- Heli.cpp (the rest of #188).
