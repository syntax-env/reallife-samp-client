# 2026-11-30: #2815, Camera's recurring values and Init_overlay's MAX_KEYWORD_LENGTH

**Done**

- Camera.cpp: the zoom smoothing speed (12 uses), the three near clip planes Process and the modes set (15) and
  `CAM_FRONT_MIN_XY` (Front's 0.0001f x and y, 10): names ours.
- Init_overlay.cpp: `VehicleNames`' row size and the four `FindExactWord(..., 14, 210)` calls are
  handlingMgr.h's `MAX_KEYWORD_LENGTH`, the original's name: cuenums' "only in the original" for the unit drops from
  6 to 5.

**Learned**

- Most of Camera.cpp's other literals are already the original's named tweak statics, or per-mode tables of
  distances and times in `IsItTimeForNewcam` and the `Process_*` functions, where a name per number would add
  little. What's left there is a function-by-function read.
