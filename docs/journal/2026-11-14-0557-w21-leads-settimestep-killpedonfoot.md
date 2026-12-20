# Wave 21 leads: SetTimeStep's clamp and KillPedOnFoot's second condition

Two leads left by #2472 (core) and #2475 (tasks); no issue. Both adopted: same bytes on both builds (`make` and
`make ARCH=arm64` identical), DWARF and rows closer to the original's, nothing worse (`dwcmp -a --types --inlined
--scopes --loclists` on Timer.o, Physical.o and TaskAttack.o, both architectures, before and after).

## Done

- **`CTimer::SetTimeStep` (Timer.h):** the PC 1.0 build's body, `if (timeStep <= 0.00001f) timeStep = 0.00001f;
  ms_fTimeStep = timeStep;`, in place of the `?:`. Every inlined copy's `timeStep` location list now has the
  original's constant 1e-05 range (ApplySpeed's five copies, ProcessCollision's two, UpdateVariables', and Update's
  through it: all `inlined-loclists` differences gone, on armv7 and arm64). The rows took the original's shape too:
  the original's Timer.h:91:47, :47, :101 (condition twice, then the store) map one to one onto ours in every user,
  where the `?:` gave three different columns.
- **`CTaskComplexKillPedOnFoot::CreateNextSubTask` (TaskAttack.cpp, original line 5221, PC's 5546):** the same inner
  `if` as #2461's `CreateFirstSubTask`: the last branch's row is 5224:11, on the `pPlayerPed` line (the `&&` after it
  is 5224:22), one column in from the outer condition, with GiveWeapon one level deeper (5228:15). Ours now has the
  last branch on the `pPlayerPed` line, 11 columns before its `&&`, as the original; arm64's rows show the same.
  `IsGangType(...) || ... == PEDTYPE_COP` (PC's order): the `||` at 5225:50 is where that order puts it with the
  continuation line at the inner `if`'s tab depth (`(` at column 8, seven tabs), as in #2461; the other order would
  need fourteen tabs. clang-format now also puts `m_pTargetPed &&` and `NoPolice()` on one line, as the original's
  5221:23/5221:27.

## Learned

- An inline's parameter with a constant range in its location list (where ours has none or only a register) was
  reassigned in the inline: a clamp written back into the parameter (`docs/symptoms/
  inlined-parameter-with-a-constant-range-was-clamped-in-place.md`).
- The original's SetTimeStep is one line (Timer.h:91): `\tstatic void SetTimeStep(float timeStep) { if(` puts the
  condition at column 47; the store's `=` at 101 is 54 columns on, two fewer than this spelling with spaces around
  `<=` and `=` gives (whitespace only, which clang-format decides here).

## Next

- Nothing left from these leads.
