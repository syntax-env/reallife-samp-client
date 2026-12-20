# 2026-11-05: the other two anim group tests (#1422)

**Done:** #2053's compare applied to its two siblings. `make` and `make ARCH=arm64` are identical, and
`tools/dwcmp.py --loclists --inlined --scopes --types` is clean on both functions on both architectures.

- `CGroupEventHandler::ComputeResponseLeaderExitedCar`: `X + ANIM_VEH_STD == ANIM_VEH_COACH || X + ANIM_VEH_STD ==
  ANIM_VEH_BUS`. The invented `FirstWaitingAnimGroup`/`SecondWaitingAnimGroup` and the FAKEMATCH are gone (the dead
  `if (pVeh)` had already gone in PR #1933). Nothing of #1422 is left.
- `CCarEnterExit::GetNearestCarPassengerDoor`: its `switch (AnimGroup)` is an `if`, written as in
  `IsCarSlowJackRequired`.

**Learned:** scratch copies with the original's spacing give the original's columns on armv7 and arm64:

- PedGroup: `       if(X + ANIM_VEH_STD == ANIM_VEH_COACH || ...` gives :17, :11 and :71. Here the base comes before the
  `==`, unlike TaskCarUtils.
- `GetNearestCarPassengerDoor`: `ANIM_VEH_COACH == X + ANIM_VEH_STD ||` with `vehicle` at column 23 gives :31, :23 and
  :67. The end of the line is fixed by the 16 columns of ` + ANIM_VEH_STD `. `ANIM_VEH_STD + X == ANIM_VEH_BUS ||`,
  tried first, lands the `||` on :68, so it's out, though the bytes match.

**Unconfirmed:** what fills the 22 columns before `vehicle` on line 74. `ANIM_VEH_COACH == ` after 4 columns of
indent has no room for the `if(`, which would then sit on line 73, while `ANIM_VEH_BUS == ` after 6 columns (`   if(`)
would put BUS first. The code doesn't tell them apart; the source uses COACH first, as the other two sites do.

**Next:** nothing left for #1422.
