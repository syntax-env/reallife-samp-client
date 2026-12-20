# 2026-11-06: TestPedStuck's frame-test else as the DWARF's nSolution flag (#1127)

Follow-up to `2026-11-06-0833-fakematch-w19-standins.md` (its PR, #2358, merged before this part).

**Done** (a closer form; the FAKEMATCH stays)
- The goto and `if (0) { stuck1: m_nStuck = 1; }` are gone. The frame test's else now sets `nSolution = 1;`. That's
  the local the DWARF lists at line 87, which our source never used. `if (nSolution == 1) m_nStuck =
  PED_STUCK_STAND_FOR_JUMP;` after the else-if applies it. This matches armv7 (1972) and arm64 (2144) with `clang.exe`,
  and the DWARF still says `const 0` for nSolution, as the original's does. `if (nSolution)` gives the same. The natural
  `else m_nStuck = 1;` is 4 bytes short on both builds. `m_nStuck = nSolution;` gives the same code, but nSolution
  then gets a `=0 =1` location list. Check a flag's DWARF with `dwcmp --loclists` as well as its bytes.
- Left: the original's `movs r0, #1` has no row. Ours carries the store's line, as the natural form and the old goto
  form did. A row-less constant probably means (**unconfirmed**) that its predecessor's branch had no location or that
  the store was merged from two lines. The flag's role is our reading, so the tag stays.
