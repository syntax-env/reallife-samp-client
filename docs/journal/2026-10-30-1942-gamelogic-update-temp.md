# 2026-10-30: gamelogic.cpp Update closer (#88, still in wip)

Closer pass over `wip/Code/Control/gamelogic.cpp` (26/29).

## Done

- `CGameLogic::Update` is 4820 bytes against 4832 (was 4808), and its stack frame now matches (0x30, was 0x38):
  the DWARF has no function-scope `NewCoors`, but a `CVector Temp` in each of the three restart cases (lines 317,
  499, 641), so each case now declares its own `Temp`. The co-op push-apart code matches too: the original
  negates `VecToOther` into its own stack slot (the stores sit on line 833, column 15 = the `=` of
  `VecToOther = -VecToOther;` at three tabs) between the two inlined `StopPlayerMovingFromDirection` calls
  (lines 832 and 834), instead of passing `-VecToOther`.

## Left

- The WASTED/BUSTED `SetStatus(STATUS_ABANDONED)` reload (the third, identical copy matches), and one score clamp
  (`subs; it lt` in the original, `cmp #0; it le` in ours; `MAX(0, x)` and `MAX(x, 0)` compile the same). See the
  draft's first comment. UpdateSkip and RestorePlayerStuffDuringResurrection are unchanged (same size).
