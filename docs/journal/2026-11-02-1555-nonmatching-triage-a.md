# 2026-11-02: nonmatching rows, batch A (vehicles and physics)

**Done**

- `CMonsterTruck::ProcessEntityCollision` matches (#1235; MonsterTruck.o has no rows left). The wheel loop is the
  `else` of `if (pColData->m_nNoOfDisks == 0) pColData->m_nNoOfDisks = 4;`. The line table puts the `= 4` (591) before
  the loop (593), and the test's columns fit `== 0` (load at the member, compare at the expression start). It also
  takes the triage's two changes: `nNoOfCollisions = 0` and the ratio-first wheel test. Before this, the draft was
  2 bytes long only because of the `this`/`this + 0x1c` spill. That came from the block order.
- `CPhysical::ApplyCollision(CEntity *, ...)` and `CPhysical::ApplyCollisionAlt` match (#1259; Physical.o has no rows
  left, and 67/67 functions match). Two changes did it:
  - ApplyCollisionAlt's `(n == 2 || n == 3)` less-bouncy arm is two arms (`n == 2`, then `else if (n == 3)`). That
    explains the original's six lines with no rows before the `n == 4` arm, and its `=2`/`=3` debug values.
  - In both functions, each outer branch ends in its own `return false;` instead of one shared one after the
    `if`/`else`.
- `make` is identical with `clang.exe`.

**Learned**

- Symptom: `docs/symptoms/or-arm-split-keeps-predecessor-fmuls-apart.md`.
  - The line-0 tail with an inlined helper's scope still attached is the branch folder merging two copies whose lines
    differ. Same-line copies keep their location (`DILocation::getMergedLocation` in the r15c tree).
  - Two arms were the only shape that keeps SimplifyCFG from sinking the `fmul`s.
- Symptom: `docs/symptoms/each-branch-returns-on-its-own-for-the-tail-merged-call.md`. The "post-RA scheduler order"
  in the old note came from which block the tail-merged ReportCollision call followed at scheduling time. Block
  placement moves the tail afterwards, so the final layout doesn't show it.
- `CPlane::ProcessFlyingCarStuff` (#1236, not claimed and not changed):
  - Writing the distance test's terms in another order or with other spellings doesn't change the code (0.968).
    Neither does closing the damage-level block before the smoke `if` (the triage's DWARF fix), or splitting
    `nDamageLevel > 0 && m_aCarNodes[nComp]` into nested `if`s.
  - The original's line table gives each of those conditions one column: 669:7 for both tests, and 676:8 for the
    bounce search's load and compare. The draft has three rows. That may point at another spelling of the two
    conditions. **Unconfirmed.**

**Next**

- Planes.o's two rows are unchanged; see above for the leads ruled out.
