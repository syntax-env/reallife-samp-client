# 2026-11-01: TaskAttack, CTaskSimpleFight's undrafted functions (chunk #165)

**Done:** drafted the five undrafted `CTaskSimpleFight` functions in `wip/Code/Task/TaskAttack.cpp`, in the original's
source order. `StartAnim`, `FindTargetOnGround` and `FightHitPed` match; `ProcessPed` is the original's size (ratio
0.88, registers only) and `FightStrike` 8 bytes long (ratio 0.6). The unit goes from 368/388 to 371/393 matching
functions (55,712 to 59,364 bytes). Added the file-scope `AE_DOUBLE_HIT_DELAYS_MS` table (`UInt32[3]`, 300/400/500,
DWARF line 59).

**Learned:**

- `StartAnim`'s end-command case tests a local copy of `m_nNextCommand` (`nStoredCommand`, a DWARF local with no
  location): `SetPlayerMoveAnim` clears the member, and the original's tests reuse the switch value.
- An `if`/`else if` chain that sets a member before a shared call (`m_nCurrentMove = 1 / 2 / cmd - 3`, then one
  `BlendAnimation`) gives a store with line 0 (merged by MergedLoadStoreMotion); the same code as switch cases doesn't
  merge. The same kind of chain (`== A || == B ...` and `== C && ...`) narrows to a byte switch (`ldrb`, no `uxtb`) where a
  `switch` on the `int8` member loads `ldrsb` (FightHitPed's blood chance, ProcessPed's attack chaining).
- A small `static const` table is promoted into the literal pool while only one function uses it
  (`docs/symptoms/static-table-promoted-until-its-second-user-exists.md`); `FightHitPed` matched once `ProcessPed`
  was drafted.
- ProcessPed's blocking path: a load PRE difference (the original keeps `m_nNextCommand` in a register across the
  block/unblock paths) came from the `if`/`else` nesting: the attack-command reset is inside `else if (m_nNextCommand
  != MCOMMAND_BLOCK)`, not after both branches.

**Next:** the five functions still undrafted (UseGun's `ProcessPed`/`AimGun`, GunControl's `ProcessPed`,
KillPedOnFootArmed's `CreateNextSubTask`/`ControlSubTask`), then ProcessPed's register rotation (`m_nComboSet` and
`m_nLastCommand` loaded at line 361 land in r3/r0 instead of r0/r1) and FightStrike's frame and FP registers.
