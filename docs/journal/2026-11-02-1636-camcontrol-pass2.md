# CamControl, second parallel pass: 0.963 -> 0.9995 at the original's size

## Done

- The user's external analysis split into two agents (#1199), each in its own worktree, then combined.
  `CCamera::CamControl` is 13356 bytes (the original's size) at idiff 0.9995 (0.9995 by mnemonic, 2 instructions only
  in the original and 2 only in ours), from 0.963 after #1351 and 0.894 this morning. Its `config/nonmatching.csv` row
  stays: the order of the two tests at 9983 is left. Changes, all backed by the binary, the line table or the DWARF,
  no new locals, no FAKEMATCH:
  - vehicle garage: `if (pToGarageWeAreIn || pZoneLikeAGarage)` (two tests; the original compares r8 there and the flag
    in the ped garage). `pZoneLikeAGarage` gets r8, the first line-of-sight test `cbnz`, the 0xe6 sb/sl swap goes, and
    every local's location list agrees (merged in #1356 with the next item);
  - the 10421 test before `DontProcessObbeCinemaCamera()` (inlined at 10432), as nested ifs (columns);
  - 9993: the `GetPedState() == PED_SEEK_CAR` test first (columns: `PlayerInFocus` at +16, `pPed` at +39, `&&` at +75):
    the tests fold into one `and`, which gives the original's `mov.w sl, #0` at 0x1c40 and settles the 9101/9995
    tail-merge tie;
  - `else if (ReqMode == CCam::MODE_TOP_DOWN_PED)` at the second jump-cut test (10505/10513);
  - 10731-10738: `if (m_bWaitForInterpolToFinish) SafeToInterpolate = false;` then `if (SafeToInterpolate)
    StartTransitionWhenNotFinishedInter(ReqMode);` (10731:15 is a separate read that 10736 reuses; 10736's `cbnz` is
    at the condition's start column, a one-operand condition).

## Learned

- The extra `if` at 10731 keeps the early JumpThreading's available-load scan (6 instructions,
  `-available-load-scan-limit`) from reaching the 10718 load, so it doesn't thread the `!m_bLookingAtPlayer` edge and
  GVN doesn't PRE `ReqMode` into a phi (`docs/symptoms/separate-flag-assignment-stops-jumpthreading-load-pre.md`).
- The "Early CSE reuse" at 9983 was a red herring: the `and` forms at the module-level SimplifyCFG either way and
  Reassociate orders it by rank.

## Next

- 9983 (0 bytes): the original tests `PlayerWeaponMode.Mode` first and `PretendPlayerInAGarage` second (the second
  compare without a debug location, a split `and`); ours, after Reassociate, the other way round. Its `Mode` is one
  column right of the indentation, as if the condition opened with an extra `(` (maybe continuing on 9984).
  Unconfirmed.
