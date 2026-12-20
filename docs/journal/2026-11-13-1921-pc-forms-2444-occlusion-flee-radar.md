# PC forms #2444: IsEntityOccluded's corner tests, SmartFleePoint's FromSubtract, DrawBlips' radarPt (wave 20)

## Done

- `CEntity::IsEntityOccluded` (`occlusion.cpp`): the second and third corners take the PC form,
  `if (bVisible || !CalcScreenCoors(...) || ...) bVisible = true;`, and so do the fourth corner and the tall boxes'
  second test, which the issue didn't name. Bytes identical on both builds, `dwcmp` OK either way. The line table
  decides it: for each of those four tests the original's `cmp r5, #0; bne` row (e.g. `occlusion.cpp:1034:23`) is
  on the same line as the inlined `CalcScreenCoors` call (`DW_AT_call_line 1034`, then 1046, 1057, 1087), one line
  after the `vTest` assignment. Android's old `if (!bVisible) { if (!CalcScreenCoors(...` put the call two lines
  below the test. The PC source still has the fourth corner in the old form.
- `CTaskComplexSmartFleePoint::ControlSubTask` (`TaskFlee.cpp`): both differences take `vDiff.FromSubtract(...)`
  (`dwcmp` had `calls-missing: CVector::FromSubtract x2` / `calls-extra: operator- x2`; now gone). Two other forms
  that the issue didn't name were fixed in the same function, because the same `dwcmp` listed them:
  `m_timer.AddTime(m_iFleeTime)` (the original inlines `AddTime` at 676, not `CTimer::GetTimeInMilliseconds` +
  `Set`) and `else if (m_timer.IsSet() && m_timer.IsOutOfTime())` (an inlined `IsSet` at 690). PC's source has the
  `IsSet` too but still `Set(GetTimeInMilliseconds(), ...)`. The function's `dwcmp` is down to the inlined
  `SetDefaultTaskWanderDir` leftovers it had before.
- `CRadar::DrawBlips` (`Radar.cpp`): `radarPt = CVector2D(0.0f, 0.0f);` adopted. Android can't tell the two forms
  apart: the inlined `TransformRadarPointToScreenSpace` folds the zeros, the stores are dead, and neither form leaves
  a row or an inlined-call DIE. Bytes, `dwcmp` and rows are identical, so the PC binary's evidence decides.

## Learned

- A `bVisible ||` test folded into an `if` gets its branch row on the condition's line, so the line it shares with
  the first call is the evidence. The column doesn't help here: the original's indentation mixes tabs, and the
  `cmp`/`bne` row's column 23 doesn't line up with ours.

## Decided

- Nothing new.

## Next

- Nothing left on #2444. For the PC port, Android's line table also puts IsEntityOccluded's fourth-corner test on its
  `CalcScreenCoors` line.
