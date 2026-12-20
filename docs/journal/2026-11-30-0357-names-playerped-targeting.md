# 2026-11-30: #2815, our names for PlayerPed's targeting and group distances

## Done

- PlayerPed: `GROUP_KEEP_UP_MIN_DIST`/`MAX_DIST` (the "keep up" line's range to the nearest member),
  HandleTapToTarget's score terms (`TAP_TARGET_SCORE_RANGE`, `TAP_TARGET_TOUCH_RANGE`, `TAP_TARGET_DIST_WEIGHT`,
  `TAP_TARGET_TOUCH_WEIGHT`; three copies, for peds, objects and vehicles) and FindPedToAttack's far-target penalty
  (`TARGET_FAR_DIST`, `TARGET_FAR_DIST_PENALTY`). Ours, marked unconfirmed.

## Learned

- The vehicle physics units (Bmx, Bike, Automobile, QuadBike, Planes) already carry most of their tuning values as
  the original's `TweakFloat`s; what's left in them is mostly one-off arithmetic. PedIntelligence's stuck test sits
  in FAKEMATCH code and is left alone.
