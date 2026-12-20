# 2026-11-03: CRope::Update, third pass: the dispatch matches, the vehicle pickup edge is too cold (#1203)

**Done:** a third pass at `CRope::Update` (`src/Code/Core/Ropes.cpp`). It still doesn't match. The code is unchanged
(5468 bytes, the original's size). The source's first comment and the `config/nonmatching.csv` row say what's
new. `make` is identical.

**Learned:**

- The earlier pass's dead statement after the switch (`EndOfRopeSpeed = aSpeeds[31] * CTimer::GetTimeStep();`),
  combined with the case order the DWARF wants (1, 2, 4, 5, 6, 3, 7), gives the original's dispatch exactly. Case 1
  goes straight into the vehicle code, case 2 to the ped test with its reload, case 5 to the objects flags test, and
  case 7 to its reload. That test reads three flag values, as the original's r4/lr/sp+0x7c do. The tbh offsets are
  within a few halfwords of the original's. What's left is register allocation (`this` in r10, frame 0x130 against
  r11 and 0x138) and where the vehicle pickup block goes (5476 bytes, `idiff -m` 0.937).
- The unused function-level locals EndOfRopeSpeed, EndOfRopeCoorsLittleHigher and ObjUp support a dead statement of
  that kind. But none of about 50 candidates did better than 5476 bytes, or 0.877 with `this` in r11. The
  candidates were arithmetic on aSpeeds, aCoors or members, stored into those locals or GapZ. Plain loads
  (`EndOfRopeSpeed = aSpeeds[31];`) don't block JumpThreading, because EarlyCSE deletes loads with no users. A
  statement whose GEPs other code reuses (m_RopeLength, m_SegmentLength, m_pWinchHookObject) gives `this` in r11
  and frame 0x138. But it also changes the CFG: case 7 is no longer threaded past the flags test, and the GEP is
  spilled.
- `__builtin_expect(Dist < 2.5f, 1)` on the vehicle loop's test (a probe, not a fix) brings `idiff -m` to 0.964
  with the 0x138 frame. The pickup block is then laid out after the loop and not tail-merged, as in the original.
  Expects on the RCTiger, WinchType and loop tests don't help. So in the original that `break` edge is likelier than
  the 4/128 that BPI's loop-exit heuristic gives it. `i = 0` instead of `break` gets threaded away, so it gives the
  same object.
- Line 829's columns put the bike clause second: `CAR || (BIKE && !pDriver) || ...`. They read as one line with
  six tabs: 71 is the first `||`, 137 `pDriver`, 146 the `||` after it, and 257 the `||` between the 539 and 473
  tests. That leaves 75 characters for the rest before the model tests, where MONSTERTRUCK's alternative takes 59.
  This order gives the same object. The ped test's columns fit `if (bPickUpPeds && !m_pWinchCarriedObject)` at five
  tabs.
- Operand orders tried with the dead statement in place, none better: the scorched/winch flags, the ped test, the
  ped loop's IsPlayer and bInVehicle, and the objects loop's null test.

**Next:** find what makes the vehicle pickup edge likelier in the original. Start with a source shape that keeps
the found block from being a plain loop exit when BPI runs. Then look for the real code after the switch.
