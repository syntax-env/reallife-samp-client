# TaskBasic: Sunbathe, UseAttractor, SitIdle and PlayerOnFire drafted (chunk #166)

## Done

- `wip/Code/Task/TaskBasic.cpp`: 673/686 → 684/696 matching functions (funcdiff on the draft, Windows `clang.exe`;
  the eight `Serialize` copies in the count aren't this unit's), on top of #1002 (merged). New, matching:
  - `CTaskComplexSunbathe::CreateSubTask` (a `switch` on the type with cases 202, 428, 418, 429, 430 in line order;
    429 picks the idle anim per `m_SunbatherType` with `MALE_1` tested first and leaves `animId` uninitialised for
    the other types, as the original does) and `CreateNextSubTask` (one `pNextSubTask`, the original's local).
  - `CTaskComplexSunbathe::CreateFirstSubTask`, with a `// FAKEMATCH` second `return NULL` (cleanup #1008; see
    `docs/symptoms/second-trivial-return-stops-call-sinking.md`).
  - Both `CTaskComplexSunbathe` constructors: "sunbathe" and "beach" now load from `.rodata` because
    `CreateSubTask` and `CTaskComplexUseAttractor::CreateFirstSubTask` (which inlines the constructor) use them too.
  - `CTaskComplexUseAttractor::CreateFirstSubTask` (a `switch` on the attractor type; the script-brain case tests
    `!GetEntity()->GetIsTypeObject() || ...bEnableDisabledAttractors`, columns 10 and 56).
  - `CTaskSimpleSitIdle::ProcessPed` (first try).
  - `CTaskSimplePlayerOnFire::ProcessPed` drafted, same size, one register/block difference left (see the draft's
    first comment). `CTaskSimplePlayerOnFire::ms_iOnFireTime` is now defined (5000) before it, so it folds.
- `src/Code/Task/TaskTimer.h`: `CTaskTimer::GetTimeLeft()` tests `m_bIsActive` first and returns 0 otherwise: the
  original's copies load it at `TaskTimer.h:70` inside the inline's range (`CTaskComplexSunbathe::CreateSubTask`'s
  `GetTimeLeft() + 1000` is 1000 when the timer isn't set). The two `TaskGangs.cpp` users already test `IsSet()`.
- `src/Code/Event/Events.h`: `CEventDamage` befriends `CTaskSimplePlayerOnFire` (it copies the damage response in).

## Learned

- A second `return NULL` stops the pre-inliner SimplifyCFG from sinking a function's `return CreateSubTask(K)`
  calls into one call with a phi argument (it allows one conditional predecessor of the return block); the debug
  compiler's `-print-after-all` shows the call count dropping at the "Simplify the CFG" after the first
  `instcombine`. New symptom file.
- `CreateNextSubTask`'s inlined `CreateSubTask(1302)` is `TASK_FINISHED`: the switch has no such case, so it only
  returns `m_pSubTask` when that already has the type.

## Next

- `CTaskSimpleDead::ProcessPed` (1280 bytes, the last undrafted function; locals and lines in `tools/locals.py`),
  `CTaskSimpleDie::ProcessPed`'s bit-test fold, PlayerOnFire's last block. Then move the unit to `src/`.
