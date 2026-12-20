# 2026-11-30: #2815, Camera's movie cameras (IsItTimeForNewcam, TryToStartNewCamMode)

**Done**

- `IsItTimeForNewcam`'s MOVIECAM15 to MOVIECAM19 distance limits (44/3, 50/3, 50/2, 57/1, 36/2 m) are the
  values of the original's `HELI_CAM_MAX_DIST_AWAY_ONE..FIVE` and `HELI_CAM_DIST_TOO_CLOSE_ONE..FIVE`, which
  `TryToStartNewCamMode` already uses for the same cases: the float literals became those names (10 uses).
- The other movie cameras' limits and placements got names of ours (`MOVIECAMn_MAX_DIST`, `_MIN_DIST`,
  `_DURATION_MS`, `_DIST_AHEAD`, `_DIST_SIDE`, `_HEIGHT`, the ground probe height and the police-car range and
  alignment): 27 `#define`s, used in both functions; the remaining `0.05f` near clip is `CAM_NEAR_CLIP_CLOSE`.

**Learned**

- Comparing a float with one of the original's `static const int`s compiles the same as the float literal (the
  conversion folds), so the int constants can stand in for the float literals with the same value.

**Next**

- Camera.cpp's `Process_*` functions, a group at a time.
