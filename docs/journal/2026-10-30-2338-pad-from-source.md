# 2026-10-30: Code/Core/Pad.cpp from source (chunk #127)

**Done:** `Pad.cpp` moved from `wip/` to `src/`: 120 of its 121 functions match and `make` is identical, with
`CPad::GetHandBrake` (same size) taken from the original through `config/nonmatching.csv`. New matches: Update,
GetWeapon, GetCarGunUpDown, GetEnterTargeting, GetFreeAimAssistance, and FixPadsAfterSave (its branch to UpdatePads
lined up once Update had the original's size). Two helper agents worked in scratch copies; their files were merged
with `git merge-file`.

**Learned:**
- Logic slips found by matching:
  - Update and GetHandBrake treat a vehicle speed below 0.42 as stopped (the draft had 0.01). Update's speed
    divisor is `0.00555556f`, and the MT bike spawns at (-2309.23, -1651.22, 483.09) facing -2.6528976.
  - Update: `CTimer::StartUserPause()` runs every time, the `bRegainControl` block sits inside
    `if (FindPlayerPed(-1))`, `bIsMTBikerActive` is cleared only after the bike spawns, and the RHYTHM_EXIT check is
    outside `if (PadNum == 0)`.
  - GetCarGunUpDown: the touch-hydraulics widget is the `else` of `if (pAutomobile)`; the joypad drive-by test is one
    condition (the draft called `IsPressed` for any controller); the tail is
    `if (bPoop && GetInputType() != JOYPAD) return 0; return -GetRightStickY();` (the draft returned 0 when bPoop
    was false).
- GetWeapon and GetEnterTargeting return 0 through one final `return 0;` reached through nested `if`/`else if`:
  per-branch `return 0`s set the register in each predecessor and cost a callee-saved register.
- GetFreeAimAssistance: `CVector2D::operator=(const CVector &)` inlined at 4198 means `vecDebug = vecScreen;`
  (docs/symptoms/vector2d-from-vector-assignment-order.md).
- The relink caught what funcdiff can't: `CPad::Initialise`'s literal pool had two GOT entries swapped, because the
  draft called `SetDebugCamPC` before `SetMapPadOneToPadTwo` (lines 167 and 166 in the DWARF)
  (docs/symptoms/got-pool-entries-swapped-only-make-sees.md).
- The DWARF can show a local as `const 0` although the source assigns it (`bDriveByButtonPresssed`): jump threading
  dropped the phi and its debug value.
- Lines 2269-2270's columns fit `CHID::IsPressed` with one argument: the original header probably defaults the
  second parameter to NULL (unconfirmed; ours passes NULL).

**Decided:** GetHandBrake goes in `config/nonmatching.csv`: the only difference is that the original tests the speed
before the bool, an order Reassociate picks by rank; every grouping and spelling of the three tests was tried (its
TODO lists them).

**Next:** GetHandBrake, if someone finds what changes Reassociate's ranks there.
