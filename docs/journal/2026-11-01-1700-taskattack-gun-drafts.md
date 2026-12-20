# 2026-11-01: TaskAttack, the gun-task and armed-kill drafts (chunk #165)

**Done:** drafted four of the five undrafted functions in `wip/Code/Task/TaskAttack.cpp`, in the original's source
order: `CTaskSimpleUseGun::AimGun`, `CTaskSimpleGunControl::ProcessPed` and
`CTaskComplexKillPedOnFootArmed::CreateNextSubTask` match; `CTaskComplexKillPedOnFootArmed::ControlSubTask` is
identical but for its tail call's offset to `CreateSubTask` (`b.w`), which follows once the unit's layout is complete
(as `DestroyCarMelee::CreateFirstSubTask`'s padding). `CTaskSimpleUseGun::ProcessPed` (source lines 2306-2750) is
still undrafted. The unit goes from 371/393 to 374/397 matching functions.

Along the way: `ControlGunMove` written with the DWARF's locals (`maxAccel`, `diff`, `CTimer::GetTimeStep`),
`CTaskSimpleUseGun`'s constructor as body assignments (the DWARF has an inlined `CVector2D::operator=` at its
line 2179), inline bodies for `CTaskSimpleUseGun::SetBurstLength`, `GetDoneFiring`, `GetIsFinished`,
`IsLineOfSightBlocked`, `CTaskSimpleGunControl::IsLineOfSightBlocked` and `CTaskSimpleDuck::PassiveControlDuck`
(none has an out-of-line copy), and `ARM_IK_AIM_RATE`/`ARM_IK_AIM_BLEND_TIME` declared.

**Learned:**

- Logic the binary corrected: `GetWeaponFireType() == FIRETYPE_PROJECTILE` (not area effect) doubles the gun
  control's attack period; the out-of-range test is on `bIgnoreWeaponRange`. `CPedFlags` has a 2-bit
  `CantBeKnockedOffBike`, so counting `: 1` fields gives bit indices off by one or two past it: check a flag's bit
  in the compiled code.
- `m_nNextAttackTime * GetRandomNumberInRange(...)` (member first) keeps the just-stored value in a register; with
  the call first, it's reloaded and the whole function's register assignment changed (0.84 to 1.0).
- Set/clear flag pairs in two branches merge only clear-then-set
  (`docs/symptoms/flag-set-clear-order-decides-branch-merge.md`); a switch that only picks a value wants the
  variable initialised and no `default:` (`docs/symptoms/initialised-switch-result-instead-of-default-case.md`).
- ControlSubTask's literal pool order comes from ISel's reverse post-order over the switch's successors; an empty
  case before the seek-entity case fixes it (the known `case-label-to-default-reorders-literal-pool.md` mechanism),
  but its label is unknown: a FAKEMATCH, cleanup #1122.

**Next:** `CTaskSimpleUseGun::ProcessPed` (2916 bytes: the pistol-whip fight task, the animation loop and the
heading code; lines 2306-2750), then `CTaskSimpleFight::ProcessPed`'s register rotation and `FightStrike`.
