# Camera.cpp: Process_FollowCar_SA matches

Part of #1199 (`Nonmatching: Core/Camera.cpp`), stacked on #1293.

## Done

- `CCam::Process_FollowCar_SA` matches; its row is gone from `config/nonmatching.csv`. Camera.cpp's only row left is
  `CCamera::CamControl` (untouched).
- Five `CMaths::Min`/`Max` calls in it take the constant first (`Min(1.0f, x)`, `Max(0.0f, x)`, `Max(1.0f,
  GetTimeStep())`), as `tools/dwcmp.py --inlined` (PR #1295) shows from the inlined `v1`/`v2` location lists. Same
  bytes, the DWARF now agrees.
- The crest-hill test (original line 4577) is `(nType == 0 || nType == 1) && fTargetAlpha < Alpha && fTempLength >=
  fCamDistance`, Alpha's test before fTempLength's. The code tests them in the same order either way. With the old
  order the frame was 0x90 against 0x88, and `Beta` (4336) went to s25 instead of s19.

## Learned

- The 8 bytes were padding, not an extra slot. Both sides have 16 four-byte and 2 eight-byte spill slots.
  StackSlotColoring sorts slots by spill weight (block frequencies of their stores and reloads). `fTempLength`'s slot
  (reloaded in the crest-hill `if`) sorted before `fCamAlpha`'s and `pPad`'s here and after them in the original.
  That left the 8-byte slots unaligned. The same frequencies steered greedy's evictions, which put Beta in another
  register. `pPad`'s location list followed from the slot sharing.
- A cheap probe for "is it block frequency?": wrap each `if`'s condition in `__builtin_expect` (both ways) and look at
  the frame. A third of 178 probes flipped it to 0x88, so the frame was sensitive to frequencies. That pointed at
  branch shapes, and the line table's columns (4577: the `Alpha` load at column 50, the second `&&` at 56) gave the
  order.
- The columns on 4577 don't all fit yet (**unconfirmed**, no code change). With a tab indent the matched line gives
  18 (the `||`), 57 (the second `&&`) and 51 (`Alpha`); the original has 32, 56 and 50. A missing space before the
  terms, e.g. `if((`, would explain 56 and 50. 32 is about where the first `&&` sits, so the original may put the
  merged `nType` test on that operator.
- New symptom: `docs/symptoms/and-term-order-sets-spill-slot-order.md`.

## Next

- `CamControl` is Camera.cpp's last row.
