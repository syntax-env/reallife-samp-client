# 2026-10-31: TaskPolice's last two functions (#179)

**Done:** `CTaskComplexKillCriminal::ControlSubTask` (3136 → 3220 bytes, matching) and `CreateNextSubTask` (1220 →
1224, matching); `Code/Task/TaskPolice.cpp` builds from `src/` (`make` identical), which closes #179.

**Learned:**

- **ControlSubTask's register difference was structure, not allocation.** The line table's columns (one tab per
  column, `docs/symptoms/line-columns-give-nesting-depth.md`) gave the nesting: the bike drive-by block (line 2207) is
  at two tabs, a sibling of the `if (!m_pCopPed->IAmDriver())`/`else` pair, so it also runs for the passenger cop;
  the draft had it inside the driver's branch. With it outside, the original's `str r1, [sp, #0x10]` (pPed spilled)
  and `add r8, pPed, #0x590` (`&pPed->m_pMyVehicle` kept live for the bike block) came by themselves (3224 bytes).
- The rest of ControlSubTask from the columns: `DirToTarget = a - b; DistToTarget = DirToTarget.MagnitudeSqr();
  if (DistToTarget < k)` wherever the DWARF's function-scope `DirToTarget`/`DistToTarget` fit the columns (`DirToTarget`
  at col 7/9/21, `m_pCriminal` two past the `=`); the bike block's distance is `m_pCriminal - vehicle` (the draft had
  the operands swapped); `bFinish` (DWARF `const 1`) guards the "no new target" tests; the non-driver's tests are
  nested (`if (partner in car || partner entering) { if (vehicle && !cant) { ... } else KILL } else KILL`), and the
  "partner not in a car" case sets `TASK_SIMPLE_CAR_DRIVE` (the draft left `TASK_NONE`: a logic fix);
  `AutoPilot.Mission` is `Int8`, compared as `Mission != 54 && Mission != 55` (`ldrb`/`and #0xfe`; the draft's
  `(Mission & ~1) != 54` sign-extends); the last register swap was `speed >= 0.2f || DistToTarget > 400.0f` written
  in the columns' order (the binary tests the distance first: `docs/symptoms/or-of-fp-compares-reordered-by-merge-and-split.md`).
- **CreateNextSubTask's `cbz` was layout.** Both cases test `!pPed->m_nPedFlags.bInVehicle` first (the inlined
  `CreateSubTask(KILL_PED_ON_FOOT)`/`(TASK_FINISHED)` are on lines 1747/1749, before `bCanDriveOff` on 1753), and the
  chase test is two `else if`s with the same body (1777 and 1788), not one `||`:
  `docs/symptoms/cbz-out-of-range-from-a-far-join-block.md`. The KILL_PED_ON_FOOT case's nesting also follows the
  columns (`if (IAmDriver)` at four tabs inside an `else` block).
- Moving the unit to `src/` swapped two `$d` symbols: `ms_fArrestRange`/`ms_fArrestAssistRange` (`.rodata`) must be
  defined after the first vtable user (`CTaskSimpleArrestPed`'s constructor); they're now just before
  `CTaskComplexArrestPed`'s constructor. Their exact place is **unconfirmed** (the DWARF gives no line for the
  definitions).

**Next:** nothing left in #179.
