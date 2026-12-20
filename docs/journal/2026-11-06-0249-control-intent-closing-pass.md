# 2026-11-06: Control closing pass: cheat, gamelogic, garages; pickups, remote and carai in part

**Done:** #1553 (cheat), #1556 (gamelogic) and #1557 (garages) taken to the wave-19 definition of done in #2263
(with #390, cheat's naming); pickups (#1561, partly), remote (#391) and carai (#317) in the follow-up PR. Bytes
unchanged on both builds.

**Learned:**

- `tools/dwcmp.py`'s `calls-extra` on an accessor (`CGarage::GetState`/`SetState` 18 times in `CGarage::Update`)
  means the original touched the member there: replacing just the flagged calls with the member left dwcmp clean
  and the bytes the same. The unflagged calls in the same function stay accessors.
- A missing local with no location is often an assignment the original made through a named temporary
  (`CalcDistanceToForbiddenTrainCrossing`'s `Bridge`/`Dist`, `CreateDeadPedMoney`'s `PickUpCoors`), and a local the
  original lacks can be a parameter it modified instead (`CreateSomeMoney`: `Amount /= Number;`, where an
  `AmountPerPickup` local, or `Amount / Number` inside the loop, gives other code).
- `tools/cuenums.py` also checks a rewrite's spelling: turning `CreateDeadPedMoney`'s ped-type tests into a `switch`
  kept the bytes and dwcmp clean but dropped `ePedType` from the unit's DWARF (case labels don't emit the enum); the
  `if` chain the original has brings it back.
- An extra `CMaths::Max` operand order shows in `dwcmp --inlined` as swapped `v1`/`v2` location lists (`=1000f`
  against a register): `Max(1000.0f, x)` is the original's.
