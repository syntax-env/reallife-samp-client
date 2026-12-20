# PC forms, wave 23: RegisterOne, LookForTarget, SetupSuspensionLines (#2551, #2552, #2553)

## Done

- **#2551** `CSkidmarks::RegisterOne` (the `eSkidmarkType` overload, `src/Code/Renderer/skidmarks.cpp`): PC 1.0's form
  adopted whole: both searches `while`s with the test in the condition, `pSkidmark` locals in both branches, `Length`
  reused for the front vector with the `1.0f` arm first (`<= 0.0f`), `Dot` instead of `Mult`, `0.5f * SideX`, and the
  replacement search's DWARF names (`Test`, `BestTest`, `BestTime`, `Center`, `Radius`). Same bytes on armv7 and arm64;
  `dwcmp -a --types --inlined --scopes` goes from 10 missing and 7 extra locals and 4 block differences to `OK`, and
  the line table's row-to-row steps agree with the original's at 286 of 288 instruction pairs (279 before). PC's
  `CReplay::Mode == 1` early return isn't in Android's code and stays out.
- **#2552** `CTaskSimpleGangDriveBy::LookForTarget` (`src/Code/Task/TaskAttack.cpp`): each fire direction's anim is an
  `if (m_bSeatRHS)`/`else` and its range test starts with `fRangeToTarget < GANG_DRIVEBY_RANGE`, then the lower and
  upper angle bounds, as on PC. Same bytes on both builds, `dwcmp` still `OK`, row steps 338 of 358 (333 before).
- **#2553** `CTrailer::SetupSuspensionLines` (`src/Code/Vehicles/Trailer.cpp`): `RwMatrixCopy(&tempNodeMatrx,
  RwFrameGetMatrix(pFrame))`. Same bytes; the copy is now one row at the statement's start (the original's 195:3),
  where the assignment gave two (at the `=` and the dereference).

## Learned

- `RwMatrixCopy` is a macro in `bamatrix.h` (reached through `Placeable.h`); its expansion takes the statement's
  column for all its rows, which is how the original's single 195:3 row tells it apart from a plain assignment.
- With `&&` chains of float compares the operand order didn't change Android's code here (all three
  `LookForTarget` range tests reordered with identical bytes on both targets).

## Decided

- Adopted all three PC forms (bytes equal on both builds, DWARF and line table no worse).

## Next

- `LookForTarget`'s range tests are five lines after each `if (m_bSeatRHS)` in the original (four in ours) and its
  angle constants span more columns than `PI / 4.0f`: unconfirmed what fills them (a blank line, another spelling of
  the constant); `tools/lines.py --cols` on 8324-8359 against the PC source would tell.
