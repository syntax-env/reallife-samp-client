# 2026-11-30: #2815, Camera's field of view values

**Done**

- Camera.cpp: `CAM_DEFAULT_FOV` (70.0f, 44 uses: the FOV the modes set, the zoom clamps and fades back to it,
  the idle and cinematic cameras' starting FOVs, the LOD multiplier's reference) and `CAM_STICK_FOV` (80.0f, 39
  uses: the stick turn rates are scaled by `FOV / CAM_STICK_FOV`). Names ours.
- Left as numbers: the 70.0f that are angles (`DEGTORAD(70.0f)`, `AIMWEAPON_EXTRA_MELEE_FIGHTING_BETA`), the Editor's
  speed clamp, the `5.0f / 70.0f` and `3.0f / 70.0f` rate factors, and the two-player cameras' 80.0f FOVs.

**Next**

- The rest of Camera.cpp's `Process_*` functions are mostly one-off tuning values; the most common left are
  `MobileSettings` percentages (`/ 100.0f`) and small factors that read fine where they are.
