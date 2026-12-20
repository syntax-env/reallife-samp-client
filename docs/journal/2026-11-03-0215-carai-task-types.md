# 2026-11-03: carai.cpp's task types named (#317, part)

Session: ai_2.

**Done**

- The cop-car code in `carai.cpp` tests the driver's primary task with `CTaskTypes` names: `TASK_COMPLEX_SEQUENCE`
  (244), and the sequence's `Contains(TASK_COMPLEX_ENTER_CAR_AS_DRIVER)` (701) and `Contains(TASK_SIMPLE_GANG_DRIVEBY)`
  (1022). `TaskTypes.h`'s values agree with the DWARF's. `make` stays identical.

**Next**

- #317: `autopilot.cpp`, `bridge.cpp` and the rest of `carai.cpp`'s literals.
