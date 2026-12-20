# 2026-10-23: Code/Vehicles DamageMgr, handlingMgr and FakePlanes from source, door in wip (#187)

**Done**

- `src/Code/Vehicles/DamageMgr.cpp` (25/25, with `G_aComponentDamage` and `DAMAGE_THESHOLD`).
- `src/Code/Vehicles/handlingMgr.cpp`: 10 of 11 match; `ConvertDataToGameUnits` is the same size and taken from
  the original (`config/nonmatching.csv`). `VehicleNames`, `HandlingFilename` and `G_bRenderDebug` defined there.
- `src/Code/Vehicles/FakePlanes.cpp`: an empty unit.
- `wip/Code/Vehicles/door.cpp`: 13 of 15 (the file's first comment).
- `Automobile.h`: the car-node ids `GetCarNodeIndexFromPanel/Door` map to (`CAR_BUMP_FRONT` ... `CAR_BOOT`).

**Learned**

- The DWARF's locals (`tools/locals.py`) fixed both of door.cpp's stack layouts: `vecVelocity`, `vecOldVelocity` and
  `vecAcceleration` are separate named vectors, so their slots aren't shared the way temporaries' are.
- `CDamageManager::GetComponentGroup`'s `>= CT_PANEL_FRONT_BUMPER` test gives the original's select polarity
  (`docs/symptoms/flag-select-constant-polarity.md` applies to integers too).
- `FindExactWord`: `docs/symptoms/flag-or-loop-variable-declaration-order.md`.
- Unit-level order matters for the relink: a constructor defined before the first function moves it in `.text`, and
  `.bss` follows definition order (`G_bRenderDebug` before `mod_HandlingManager`).

**Next**

- cargen.cpp and Floater.cpp (the rest of #187).
