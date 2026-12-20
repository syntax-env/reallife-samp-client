# 2026-10-30: PlayerPed second pass (#160)

## Done

- `wip/Code/Peds/PlayerPed.cpp` went from 86 to 96 of 106 functions matching. Newly matching: `AnnoyPlayerPed`,
  `DoesPlayerWantNewWeapon`, `CanPlayerStartMission`, `HandleSprintEnergy`, `ControlButtonSprint`,
  `HandlePlayerBreath`, `UpdateCameraWeaponModes`, `SetInitialState`, `ProcessGroupBehaviour` and
  `DrawTriangleForMouseRecruitPed`. `ProcessAnimGroups` got closer (900 to 908 of 944 bytes). The unit stays in
  `wip/`; its first comment lists what's left. `make` is identical.
- No FAKEMATCH. Every change follows the line table's columns or the DWARF; `ProcessGroupBehaviour`'s
  `(CPed *)` cast is a plausible form the columns can't confirm (commented in the source).

## Learned

- Most of these came from reading the columns, as in Pad.cpp. Several drafts were logically wrong, not just
  shaped wrong:
  - `CanPlayerStartMission` is `NonTemp == NULL && (Primary == NULL || Primary is CAR_DRIVE) && SecondaryAttack ==
    NULL && IsAlive()`, not an `||` of the first two.
  - `DoesPlayerWantNewWeapon` returns **false** in a car (`if (A || B) return true; if (bInCar) return false;`;
    symptom `two-constant-returns-merged-into-an-or.md`). Its jetpack test checks `AIMWITHARM` twice, the second
    time negated (one `&&` per line at column 2), so it's dead. There's no separate `AIMWITHARM` return.
  - `SetInitialState` clears `m_pAttachToEntity` and the ammo unconditionally and sets `bUsesCollision` directly
    when it's clear (symptom `conditional-bitfield-set-reads-64-bits.md`).
- Operand order from columns: `ControlButtonSprint` has `Min(fMaxLimit, counter + tapAdd)` (the shared
  `PLAYER_SPRINT_SET` GOT load has the first use's column) and `fXxxSub * CTimer::GetTimeStep()` (the member at 138,
  the `*` at 149 with no spaces). `HandlePlayerBreath` has `2.0f*fRate*CTimer::GetTimeStep()` and
  `bUnderwater == true && !IsCheatActive(70)` (col 17 = `==`).
- `HandleSprintEnergy`: `DoesNotGetTired || m_bAdrenaline || fRate == 0.0f` on one line. Clang tests the float
  before the flag, but the columns (61, 95, then 81 for the flag's member) give the source order. A
  `float ts = CTimer::GetTimeStep() * fRate;` at the top (line 5438) is sunk to its use.
- `UpdateCameraWeaponModes`' case order comes from the cases' line numbers (2023 RL, 2026 RL_HS, 2030 sniper, 2033
  M4, 2036 camera): evidence, not a pool-order guess.
- `DrawTriangleForMouseRecruitPed` assigns `pos` in both arms (see the extended
  `call-before-branch-hoisted-from-both-arms.md`).
- `ProcessAnimGroups`: the columns show `else if(GetPlayerData()->m_MeleeWeaponAnimReferenced==ANIM_STD_PED)
  bRemoveStdMeleeCombo = false;` (no spaces, col 55) after each combo block. The final tests are
  `bRemoveXxx && GetPlayerData()->...` without `== true` (member at col 46/48).
- `ProcessWeaponSwitch` loads the camera mode `ldrh`, so its two mode switches are now `!=` chains
  (`int16-compare-chain-loads-unsigned.md`). That's **unconfirmed** until the function's jump tables match: the
  original's are `tbh` because the out-of-ammo block is laid out last.
- `ProcessControl`'s two `ClearLookFlag` calls are sunk into one block (line 0) in both builds; only the block
  placement differs. Unexplained.

## Next

- `ProcessControl`'s block placement at line 962: compare branch probabilities (`-print-after-all`, the
  MachineBlockPlacement input) between ours and variants.
- `ProcessWeaponSwitch`: get the out-of-ammo block (line 1930) laid out after the cycling code. The 1795 flags
  share one column (117) for the bit-11 test and `m_bDontAllowWeaponChange`, which may mean one operand.
- `FindWeaponLockOnTarget`'s `cmp r4, #0; bne` (no `cbnz`): ARMConstantIslands only folds when the branch kills
  CPSR, so look for what keeps the flags live (kill flags lost in some pass).
- `SetRealMoveAnim` (`this` in `sb`, spilled here) and `HandleTapToTarget` (register and constant choice) are the
  big ones left.
