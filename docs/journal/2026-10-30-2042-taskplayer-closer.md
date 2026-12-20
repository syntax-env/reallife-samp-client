# 2026-10-30: TaskPlayer.cpp, four more functions (#177)

## Done

- `wip/Code/Task/TaskPlayer.cpp` from 26/35 to 30/35 matching functions: `PlayerControlDucked`,
  `PlayerControlZeldaWeapon`, `PlayerControlFighter` and `CTaskSimplePlayerOnFoot::ProcessPed` now match.
- Logic fix in `PlayerControlZeldaWeapon`: the draft read the pad whenever `Using1stPersonWeaponMode()` was on; the
  original only reads it when the weapon isn't first-person or two-player controls are on, and otherwise leaves the
  stick at zero (assigning `CVector2D(0, 0)` in first-person weapon mode).

## Learned

- The inlined calls' `call_line`s (`llvm-dwarfdump -c`) gave the shapes: `CVector2D::operator/=` at its own line
  means the stick vector is built from the raw pad values and divided as a separate statement (fixes the
  `x*x`/`y*y` order in `PlayerControlDucked`); in `PlayerControlZeldaWeapon` one `operator=` (1264) and one
  `operator/=` (1269) serve both paths, so the source assigns in both arms of a nested `if`/`else` and divides once
  after it (`docs/symptoms/vector-divided-as-its-own-statement.md`).
- `PlayerControlFighter`'s tail: one `ControlFight` call per branch (`if (y < 0) ControlFight(3); else
  ControlFight(5);`, lines 1233/1235 and 1240/1242) instead of a ternary argument; LLVM merges all of them into the
  break-out command's call.
- `ProcessPed`: `bWasMoving` is raised by `if (chainsaw && fighting && move == 4) bWasMoving = true;`, which LLVM
  turns into an `orr` of the recomputed compare (`docs/symptoms/flag-raised-by-if-becomes-an-orr.md`).

## Next

- Still not matching: the `CTaskSimpleSwim` constructor (store order), `ProcessSwimAnims` (`m_loaded == 1`, the
  #432 cast would fix the compare; a predicated `RegisterReference` remains), `ProcessSwimmingResistance` (one
  spill), `ProcessEffects` (`CreateFxSystem`'s out-of-line copy, a duplicated `AddAudioEvent` call). See the draft's
  first comment.
- `ProcessPlayerWeapon` and `CTaskSimpleSwim::ProcessControlInput` aren't drafted.
