# 2026-11-05: #1319 PositionAnyPedOutOfCollision: the FAKEMATCH was a dead vecDiff statement

**Done**

- `CPed::PositionAnyPedOutOfCollision` matches from natural source; the FAKEMATCH (`SetPosition(CVector(...))`) is gone.
  Four source changes, all from the DWARF:
  - Line 1392 is `vecDiff = vecPosition - vecOldPosition;`, dead. arm64's DWARF has the inlined `operator-` at call line
    1392, with `vector.h:114:85/111` on the two loads after `FindZCoorForPed`; armv7 has no trace of it. This fixes
    the phi order on its own (with `vecPosition - GetPosition()` too).
  - Line 1381 is `vecPosition.y = GetPosition().y - 3.5f;`. The `-` is at 1381:34, one column left of where
    `vecOldPosition.y - 3.5f` puts it, as 1386:35 is in the same statement one tab deeper. The y load's 1379:17 comes
    from `vecOldPosition` having a reader at 1392, not from 1381. This also fixes the one line-0 row left at the start
    on each architecture (a DBG_VALUE one instruction off), so `vecPosition - GetPosition()` at 1392 is out.
  - The 999s are `fBestDistance = 999; fBestDistanceCar = 999;` in the free lines before 1379, not initialisers: the
    DIEs list both before `nSteps`, and constant DBG_VALUEs come out in reverse order.
  - `bFoundCar = true;` comes after `vecBestPositionCar`, as `bFound` does in the other arm: its location changes at
    +0x13a/+0x14c, and the line-0 rows at 1415 follow.

**Checked**

- `make` and `make ARCH=arm64` identical, `tools/format.sh --check` clean, `tools/dwcmp.py` OK on both.
- Against the original: the function's line rows agree on both architectures (same line-0 rows; every line maps to one
  line, every column at that line's indentation offset), and the DIEs agree (location ranges, local order, inlined
  ranges) but for the next point.

**Learned**

- See `docs/symptoms/dead-statement-only-the-other-architecture-records.md`. The issue's "undecidable" came from
  comparing with `tools/dwcmp.py` and with the FAKEMATCH's rows: never with `tools/locals.py` on arm64, and never with
  DIE order, which `dwcmp` doesn't check. Earlier claims that a form gave "exactly the FAKEMATCH's rows" were true,
  but those rows didn't agree with the original's.
- `tools/dwcmp.py` printing OK says nothing about columns or DIE order.

**Unconfirmed**

- Why the z load stays at 1382:32 while the y load takes 1379:17 wasn't traced: the source gives the original's rows,
  the mechanism is unexplained.
- The two 999 lines' exact place (1375-1378) and spelling: two statements in this order fit; `a = b = 999` should
  reverse them, not compiled.
- arm64's DIEs differ in one point, not from this function: the original lists `CMatrix::GetTranslate` before
  `CSimpleTransform::GetTranslate` inside `GetPosition`, ours the other way round, and `OurPedCanSeeThisEntity` has an
  inlined `CMatrix::GetTranslate` ours lacks. Probably `CPlaceable::GetPosition`'s body in `Placeable.h` (its lines
  139-141). It doesn't reach the library, whose DWARF is grafted.

**Next**

- Other "tie" FAKEMATCHes with a local listed `[no location]`: run `tools/locals.py` on both architectures first.
