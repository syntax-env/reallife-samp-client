# 2026-11-06: TaskAttack.cpp's real DWARF leftovers and most of the intent read (#1633)

**Done** (on top of #2356): the "real differences" #2356's Released comment listed are fixed, bytes unchanged on
armv7 and arm64. `tools/dwcmp.py -a --types --inlined --scopes` flags 28 functions, down from 37; cuenums is
unchanged (60/61 enums, only the unused file-local `HIT_*` enum left). The read covered the file up to
KillPedOnFootArmed::ControlSubTask (about line 5240) and the drive-by's direction code, RoadRage, KillPedFromBoat
and SeekCoverUntilTargetDead. It named the melee.dat combo flags (`MCOMBO_FLAG_*`, names ours), the hit levels,
attacks, bones, ped frames, weapon skill and gun commands still written as numbers, and added three `original bug`
notes.

**Learned**
- **A missing inlined accessor means the original spelled the member out.** Where dwcmp lists `calls-extra:
  CPed::GetWeapon` and the original's line table has no `Ped.h` row for the slot address, the original wrote
  `pPed->m_WeaponSlots[pPed->m_nCurrentWeapon]`. The same goes for `GetPedType`/`m_nPedType`, `GetWeaponType`/
  `m_eWeaponType` and `GetWeaponAmmoTotal`/`m_nAmmoTotal`. The bytes don't change, so only the DWARF tells.
- **Case order in the source shows in `calls-moved` and `order:`.** Inlined-call lines and local declaration lines
  give the original's case order (KillPedOnFoot's CreateNextSubTask: DRIVE_TIMED, LEAVE_CAR, ..., DRAG, PAUSE;
  ControlSubTask: DRAG before MELEE). Reordering the cases didn't change a byte here.
- **A bool that only skips a switch can be the switch's own variable.** ControlSubTask's `bSwitch` isn't in the
  DWARF. `if (newTaskType == TASK_NONE) switch (...)` gives the same bytes: only the pause path sets newTaskType
  before the switch, and jump threading removes the test. Whether the original wrote exactly this is
  **unconfirmed**. The line table puts the switch at depth 2 with a 7-character prefix before `m_pSubTask`, which
  could be a cast.
- **Lexical blocks the DWARF has or lacks can come from early returns and `else`.** FireGun's `nDuration` is at
  function scope: `if (... != WEAPONSTATE_FIRING) return;` comes before it. StealthKill's `vecDelta` block covers
  the rest of the function: `if (m_pAnim == NULL && m_bAnimAdded) return false; else { ... }`, and the line table
  puts that test at depth 1. Stealth's `iTimeLapsed` is declared before its `if`.
- dwcmp pairs calls in inlined callees by line offsets. Where the original has longer bodies (comments, blank
  lines), it reports the same callee as missing at one line and extra at another, as in KillPedOnFootMelee's
  CreateSubTask copies. A comment line added inside a function can also produce a new `calls-moved`. Keep added
  comments outside function bodies, or on the same line as the code.
  **Corrected (2026-11-06-1032):** in KillPedOnFootMelee's ControlSubTask/CreateNextSubTask and
  DestroyCarMelee::CreateNextSubTask these weren't line-offset artefacts but real shape differences: the callee's case
  order, `if (!bStayInSamePlace)` arms the other way round, and a manually inlined `CreateSubTask(TASK_FINISHED)`
  (`2026-11-06-1032-taskattack-closing.md`).

**Next** (#1633): read the rest of the unit: KillPedOnFootArmed::ControlSubTask's tail, CreateSubTask and
LineOfSightClearForAttack, the gang drive-by (Serialize to FireGun), DestroyCar/DestroyCarArmed/DestroyCarMelee,
KillAllThreats, KillPedGroupOnFoot and the stealth kill. Then explain or fix dwcmp's last 28 entries (the PR lists
them).
