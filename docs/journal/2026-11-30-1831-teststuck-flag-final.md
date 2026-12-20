# 2026-11-30: TestPedStuck's nSolution flag kept as final (#1127)

**Decided (maintainer):** `CPedStuckChecker::TestPedStuck` keeps `else nSolution = 1;` with `if (nSolution == 1)
m_nStuck = PED_STUCK_STAND_FOR_JUMP;` after the else-if, and the FAKEMATCH tag goes. The comment keeps the mechanism and
what's unexplained.

**Learned:**
- The line table and the block layout put the original's `if`s in our order. Frame test at 117, its body at 120-138,
  `else` at 141-149, the collision-record `else if` at 150, `= 2` at 199, the stuck test at 208. The `= 1` arm's
  block sits where ours does.
- With the natural `else m_nStuck = 1;`, every spelling of the stuck test is 1968/2140 bytes against 1972/2144:
  `!= PED_NOT_STUCK`, plain `m_nStuck`, reversed, `>`, and a braced `else`.
- The `else` arm holding both `nSolution = 1; m_nStuck = 1;`:
  - with nothing reading `nSolution` afterwards: 4 bytes short;
  - with `if (nSolution == 1) m_nStuck = 1;` (in either order inside the arm): 4 bytes short;
  - with `if (nSolution) m_nStuck = nSolution;`: matches the bytes, but `nSolution` gets a `=0 =1` location list
    where the original's is `const 0`. So the original only compared it.
- Unexplained: the original's `movs #1` has no row, as a merge of two `= 1` stores on different lines gives. Its
  `else` spans about 9 code-less lines, and the PC's arm also copies `m_pPlayerData` into `pEntity`'s slot. So the
  arm likely held more than one statement.
