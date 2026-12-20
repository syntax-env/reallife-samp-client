# 2026-10-31: Init_overlay's WeaponInfo and PedStats initialisers (#138)

**Done:** another pass on `wip/Code/Core/Init_overlay.cpp`'s four non-matching functions, reading the DWARF's locals
and the line table's columns. `CWeaponInfo::Initialise` matches; `CPedStats::Initialise` matches but for its tail
call's offset (below); `CTaskSimpleFight::LoadMeleeData` (16 bytes short) and `CTimeCycle::Initialise` (same size)
are left. The unit stays in `wip/`.

- `CPedStats::Initialise`: the DWARF's loop counter is `uint16 i`; with it the loop keeps
  `&ms_apPedStats[i].m_iDefaultDecisionMaker` as its induction pointer and the stores come out in the original's
  order (160 bytes, every instruction aligned). Its `b.w LoadDefaultDecisionMaker` is resolved inside our object,
  so `funcdiff` still sees LoadMeleeData's 16 bytes in its offset.
- `CWeaponInfo::Initialise`: the memset of 0x1c-0x2f starts after `m_nFlags` in the original, so `m_nFlags = 0` isn't
  next to the run of zeroed fields in the source; moving it anywhere after `m_SkillLevel` matches (a sweep of every
  position of seven fields), and after `m_SkillLevel` fits the line numbers (`m_nAmmo` 4526 ... `m_nReqStatLevel`
  4531). The DWARF's second block with its own `i` over the `__aeabi_memclr4` is a loop clearing
  `ms_aWeaponAimOffsets` field by field (its first `=` at the memset's column 37); both loops declare their `i`.
  `docs/symptoms/zero-field-out-of-struct-order-splits-the-memset.md`.
- `LoadMeleeData`, shape fixes from the columns, no byte change: `*pLine == '#'` (the `||` at 5169:20),
  `strcmp(aTempName, GetAnimGroupName(i))` (the inner call at 5213:30), the START_COMBO/START_LEVELS tests inside an
  `else` block (depth 3), `filePosn`/`lineNo` initialised to 0 (constant locations listed before the others), and
  `GetHitSound` through its DWARF local `AudioEvent` with a `default:` (lines 5320-5352). What's left is the frame:
  the original keeps `&vecHitLevel` in r5 over the loop and so spills `nCurrentLine + 1` across the switch.

**Learned:** a call's column is its callee's first character, so an inner call's column gives the arguments before
it (`docs/symptoms/strcmp-argument-order-from-the-column.md`). MemCpyOpt's memset takes the line of the run's second
store.

**Next:** LoadMeleeData's frame (what makes the original keep `&vecHitLevel` live; lines 5188-5198 between the
levels `sscanf` and the copy carry no code), then TimeCycle's GOT order (Green, Red, Blue in the original's
preheader, Green, Blue, Red in ours), which would be the one same-size function for `config/nonmatching.csv`.
