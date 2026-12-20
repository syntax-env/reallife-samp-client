# 2026-10-30: Code/Event/Events.cpp from source (776/779 matching)

**Done** (chunk #114, another pass on the parked draft). Every function was already drafted; 17 didn't match. 14 more
match now, and the unit builds from `src/` with the three left (all the original's size) taken from the original
through `config/nonmatching.csv`; `make` is identical.

- `CEventVehicleOnFire::AffectsPed`, `CEventVehicleToSteal::AffectsPed`, `CEventAcquaintancePed::TakesPriorityOver`,
  `CEventGunShot::TakesPriorityOver`/`AffectsPed`, `CEventDeadPed`/`CEventBuildingCollision`/`CEventAttractor::
  AffectsPed`, `CEventKnockOffBike::SetPedSafePosition`, `CInformFriendsEventQueue::Add`,
  `CPedDamageResponseCalculator::AccountForPedArmour`/`ComputeWillForceDeath`, `CEventDamage::ComputeBodyPartToRemove`
  and `ComputeDamageAnim` (helpers on scratch copies did most of the damage and AffectsPed ones). Every shape follows
  the line table's columns, `decl_line`s or `call_line`s; no new FAKEMATCH.
- Logic slips fixed on the way: `CGeneral::GetRandomNumberInRange(a, b)` excludes `b`, and several calls were written
  as `(a, b - 1)` (the pool constant is `b - a`): `ComputeBodyPartToRemove` could never pick its fifth body part,
  `ComputeDamageAnim`'s arm/leg and stomach animations, `CInformFriendsEventQueue::Add`'s delay and
  `CEventAttractor::AffectsPed`'s chances were one short. `ComputeWillForceDeath`'s cases were reordered as the
  DWARF's locals say (the katana case first).
- Linking it showed what funcdiff can't: `CEventCarUpsideDown`'s destructor calls `RegisterReference`, not
  `CleanUpOldReference` (the game's bug, kept and commented). And the layout: `CEvent::GetSoundLevel` sits after
  `IsValid` (line 89), and both event queues' `Init` call `Flush()` (inlined), which puts `Flush` before `Add` in the
  module because LLVM orders functions by first reference.

**Left** (`config/nonmatching.csv`): `CPedDamageResponseCalculator::ComputeDamageResponse` (the inlined
`CEventDamage` constructor stores its zeroed `CPedDamageResponse` in another order; the out-of-line constructor
matches; a destructor, an initialiser list and a memset in the header changed nothing), `CEventDamage::AffectsPed`
(one branch's polarity after the same-group test at line 2455; lines 2456-2472 hold no code, and `fDist`'s
`decl_line` 2433 sits before `fLightLevel`'s 2437 although its `DotProduct` is at 2444, so the stealth block's shape
is unexplained) and `CEventDamage::ProcessDamage` (literal-pool order only: the switch lookup table's block follows
the random-range block in our IR; moving it in the IR changes the layout too, so it's not only that).

**Learned** (symptom files): `== false` keeps a bool `and`'s return apart where `!` merges it; a bitfield test is
widened when it's the middle `&&` operand the columns put before a `!=` LLVM speculates; two type tests on one long
line are one `return` expression.

**Next:** the three functions above.
