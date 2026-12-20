# 2026-10-19: Code/Peds (2/9) decompiled (#155)

**Done**

- `Code/Peds/CivilianPed.cpp`, `CopPed.cpp`, `DummyPed.cpp`, `EmergencyPed.cpp` and `Gangs.cpp` build from source
  (50 functions); the library is identical with 22 units from source. Stacked on #216 for its headers.
- New headers: `Peds/CivilianPed.h`, `Peds/DummyPed.h`, `Peds/EmergencyPed.h`, `Peds/Gangs.h`, partial
  `Core/Dummy.h` and `Control/carctrl.h`; `CPopulation`'s group tables and two inline lookups.
- `tools/lines.py`: an original function's instructions grouped by the source line they came from.

**Learned**

- A class whose destructor is implicit in the original must not declare one: a declared-but-undefined virtual keeps
  the vtable out of the unit and stops the constructor's calls from being devirtualised (`CEmergencyPed`).
- `if (!f()) A; else B;` and `if (f()) B; else A;` test the bool differently (`cmp #0; beq` vs `cmp #1; bne`).
- The line table (`tools/lines.py`) shows the original's statement order and where each return or branch belongs.

**Next**

- FAKEMATCH cleanup #217 (`AddCriminalToKill`'s store order); the remaining `Code/Peds` chunks.
