# 2026-10-31: EventHandler and PedGroup deep dive (#116, #157)

**Done**
- `EventHandler.cpp` (#116): 131 to 133 of 145 functions with `tools/funcdiff.py`.
  - `ComputePedSoundQuietResponse` matches with the DWARF's locals: `iSpotTime` (`GetTimeHeard()`, now inline in
    `Events.h` as the DWARF has it: no out-of-line copy exists) and `vTargetPos` declared before the switch. Its
    inlined copy in `ComputeEventResponseTask(CEvent *, CTask *)` follows: that function is now the same code
    (idiff 1.000) and differs only in its tail call to `ComputePedCollisionWithPlayerResponse`.
  - `HandleEvents` matches: `bReadyForNewTask` starts true and is cleared by `if (pTaskActive &&
    MakeAbortable(...) == false)` (the DWARF's `const_value 1`), the both-null branch tests `bReadyForNewTask ==
    false` first (the inlined `UnTick` at line 589 comes before the response at 595) and the both-null test is
    `!p && !q` (symptoms `if-else-order-from-an-inlined-call-line.md`, `null-pair-test-written-with-not.md`).
  - `ComputeKnockOffBikeResponse` rebuilt with the early returns the columns show (no code change).
- `PedGroup.cpp` (#157): `ComputeResponseLeaderEnteredCar` is now the original's size (1676; was 1664): the
  bike/quad test computes `bForceFront`, a separate `if (bForceFront)` clears it when the front seat is taken, with
  the passenger test negated as line 1811's columns spell it (`flag-computed-then-tested-in-its-own-if.md`).
  `GetTask`, `GetTaskSlot`, `GetTaskDefault`, `CountMembers` and `CountMembersExcludingLeader` follow the DWARF's
  locals (`pTask`, `iSlot`, `iCountResult`; same code). funcdiff 181 to 182 of 187.
- `General.h`: `CGeneral::GetRandomNumberInRange(float, float)` has the DWARF's local `num` and the line table's
  expression, `float num = GetRandomNumber() / 2147483648.0f; return (num * (max - min)) + min;` (columns 14/32 on
  line 136, 21/14/29 on line 137 in `CAEAudioUtility::GetRandomNumberInRange`). Same code everywhere `make` checks.

**Learned**
- PedGroup's `CTaskSimpleChat::Serialize` and `CTaskComplexSeekEntity<Standard>` copies aren't PedGroup's to match:
  the linker kept savegame_overlay.o's and a Task unit's copies (by address in `config/units.csv`). The
  `CTaskSimpleNone` weak copies are PedGroup's and already match.
- ComputeSpecialResponse and ComputeKnockOffBikeResponse share a pattern: ours merges stores of `m_pTaskEventResponse`
  that the original keeps per branch (backend tail merge in one, IR sinking in the other). Unsolved.
- Columns were inconsistent in `ComputeVehiclePotentialCollisionResponse` and `ComputePotentialPedCollideResponse`
  (bodies deeper than their ifs, case bodies at one tab): they don't fit one tab per level there.

**Next**
- `ComputeResponseLeaderEnteredCar`: the preheader schedule and one latch compare (`cmp #5; ble` against `cmp #6;
  blt`); LSR is the suspect (the `-emit-llvm` IR still has `icmp slt %iv, 6` in both latches).
- `ComputeResponseLeaderExitedCar`: the switch form with the register allocation fixed.
- The SeekEntity template's `CreateNextSubTask` cbz (counts in nine drafts).
