# 2026-11-03: CTaskSimpleFight::ProcessPed matches: the chainsaw test (#1261)

**Done:** `CTaskSimpleFight::ProcessPed` (`src/Code/Task/TaskAttack.cpp`) matches with both compilers; its
`config/nonmatching.csv` row is gone, TaskAttack.o is 400/400 and `make` is identical. The arm64 build
(`GTASA_CLANG=linux tools/cc.sh --arch arm64`) matches `lib/arm64-v8a` instruction for instruction too, once
`CHaptics::StartContinuousEffect` is empty there (the arm64 original calls `FindPlayerPed(-1)` at line 356 and nothing
else; that header change wasn't committed). The fix is a logic slip: the moving attack's
`if (m_nNextCommand == MCOMMAND_ATTACK_2 && pPed->IsPlayer())` is `if (m_nComboSet == MCOMBO_CHAINSAW && ...)`.

**Learned:**

- The IR-first method (optimised IR round trip with `-emit-llvm-uselists`, a module with only the function and
  `FightHitPed` defined, so `AE_DOUBLE_HIT_DELAYS_MS` keeps its two users and isn't promoted into the literal pool)
  ruled out a tie: 552 single-branch weights, 3000 random multi-branch weights, every in-block instruction move and
  every single block move in the IR changed nothing in the rotation. So the allocation wasn't on a tie, and the
  difference had to be a use.
- The arm64 original has the same rotation (comboSet in `x8`, ours `x11`) and a second difference the armv7 diff
  hid among the register changes: `cmp w8, #0xc` where ours has `cmp w2, #0xc`, `w2` being the freshly loaded
  `m_nNextCommand`. In the armv7 original the same compare reads `r0`, which still holds the line 361 load of
  `m_nComboSet` on that path. That use keeps `m_nComboSet` live through the attack path, so greedy queues it before
  the block path's `m_pAnim`, flags and `m_nNextCommand` and gives it `r0`. Line 463's columns (the `&&` at 38,
  `IsPlayer` at 47, `if(` at 6) fit `m_nComboSet==MCOMBO_CHAINSAW` exactly.
- Earlier passes compared registers on armv7 only, where every changed line looked like the same rotation.
  `docs/symptoms/compare-on-the-wrong-member-shortens-a-live-range.md` has the lesson.
- The original disassembly of this function stops at its first literal pool (+0x2bc) with `--disassemble-symbols`:
  take the range from `llvm-nm -S` with `--start-address`/`--stop-address` and `-j .text`.

**Next:** nothing on this function; the unit has no rows left in `config/nonmatching.csv` (issue #1261 can close).
