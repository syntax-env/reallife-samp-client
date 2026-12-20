# 2026-10-31: Narrow-load FAKEMATCHes: if/else chains and `!= true`

**Done:** worked through the "signedness and narrow loads" cleanup family (#730, #718, #449, #448, #433, #432, #465).
Every `(UInt8)`/`(uint8)`/`(uint16)` cast on a switched member and every `*(uint8 *)&...->m_loaded == 1` read in
`src/` is gone, with `make` identical:

- `switch` → `if`/`else if` chain on the member: `CAEVehicleAudioEntity::JustGotInVehicleAsDriver`,
  `JustGotOutOfVehicleAsDriver`, `ProcessDummyStateTransition` (#730); `CEntity::PreRender` (#718);
  `InteriorGroup_c::SetupPeds` (#448); `CTaskComplexPartner::CreateNextSubTask` (#433); `CBouncingPanel::ProcessPanel`
  (two unmarked `(uint16)` casts in door.cpp); in `wip/`, `CAutomobile`'s constructor and `VehicleDamage` (unmarked
  casts too; both still match).
- `if (p->m_loaded != true) { request } else { reference }`: the three `StreamRequiredAnims` in TaskPartner.cpp (#432),
  `InteriorGroup_c::ReferenceAnims` (#449), and the same eight tests in `wip/Code/Task/TaskGangs.cpp` and two in
  `wip/Code/Peds/PlayerPed.cpp` (no draft function lost or gained by those).
- `CPlayerPed::FindSprayableBuilding` (wip) matches now: `if (p == NULL || LOSBlockedBetweenPeds(this, p) == true)
  p = NULL;` gives the original's `cmp r0, #1; it eq` (and its register choice, which had been the listed problem).

**Learned:**

- Not the types, not the flags. The DWARF's `Int8` is `signed char` (as #539's thread found), the enum-looking fields
  (`m_state`, `m_groupType`) are plain `int8` members, and no flag is involved: `-fstrict-enums` only adds range
  metadata to enum-typed loads, `-fshort-enums` changes nothing for an `int8` member, and `-funsigned-char` only
  affects plain `char` (on a probe, none of the three, nor `-fsigned-char`, changes the `sext` + `switch i32` of a
  switch on a `signed char` member). The cause is how LLVM 5 treats a C++ `switch` against an `==` chain (IR
  checked on a probe with `tools/cc.sh ... -S -emit-llvm`): the switch is `switch i32 (sext i8 x)` and InstCombine can only narrow a
  switch by known leading zero bits, so the sign extension stays (`ldrsb`); the chain's compares are narrowed one by
  one to `icmp eq i8 x, C`, SimplifyCFG merges them into `switch i8 x`, and CodeGenPrepare widens that with `zext`
  (`ldrb`). A `(uint8)` cast reaches the same `zext`, which is why it "worked".
- `bool` tests: `b`, `!b`, `b == true`, `b == false` all become `icmp eq i8 b, 0` (`cbz`); `b != true` becomes
  `icmp eq i8 b, 1` (`cmp #1`). The line table gives the polarity away: the not-loaded branch's inlined
  `RequestAnimations` is on an earlier line than `AddAnimBlockRef`.
- #465 (`GxtCharMakeUpperCase`) is a different thing: the original truncates the 16-bit difference (`sub`, `uxth`,
  `cmp #0x19`, `ls`, then `uxtah` for the store). Every range-test spelling tried (`>=`/`<=` in both orders and
  nestings, `||` negation, a `case 'a' ... 'z'` range, a ternary, other spellings of the `- 32`) narrows the compare
  to 16 bits but gives `cmp #0x1a; lo` and `addlo`; only `(GxtChar)(*src - 'a') <= 'z' - 'a'` matches. No local or
  inlined helper in the DWARF; a macro would leave no trace, so the cast may well be the source. Left open.

**Decided:** no flag change; nothing in `tools/cc.sh` was touched.

**Next:** other drafts may still carry the same workarounds under other names (an unmarked cast on a switched
member, a `bool` read through `uint8`): `grep -rnE 'switch \(\((u?int(8|16)|UInt(8|16))\)' src wip` is empty now.
