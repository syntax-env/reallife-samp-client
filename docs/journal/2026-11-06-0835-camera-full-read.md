# 2026-11-06: Camera.cpp's line-by-line read (closing pass)

## Done

- `Camera.cpp` (#1590): the whole file read top to bottom, on top of #2338. Numbers that the compile unit's enums
  name: `CHID::GetInputType()`'s `HID_INPUT_TYPE_*` (30 tests), `MobileSettings::Get((MobileSetting)25)` and the like
  (`MS_JoypadLookX/Y`, `MS_MouseSensitivityX/Y`), `m_iTypeOfSwitch`'s `TRANS_INTERPOLATION`/`TRANS_JUMP_CUT`,
  `IsItTimeForNewcam`'s and `TryToStartNewCamMode`'s cases and the `SequenceOf*Cams` tables (`MOVIECAM*`,
  `MOVIECAMPLANE*`, `CAM_ON_A_STRING_LAST_RESORT`), `GetArrPosForVehicleType`'s `APR_*`, `ConvertPedNode2BoneTag(PED_HEAD)`
  (the frame enum cuenums listed as only in the original), `BONETAG_HEAD`, `VEHICLE_TYPE_*`, `BIG_MESSAGE_WASTED`,
  `TARGET_FLIGHT`, `CCam::MODE_NONE`/`MODE_FLYBY`, the `FOLLOW_PED_*`/`FOLLOW_CAR_*` rows, `CAM_COL_VARS_MAX`.
- `Camera.h`: `CCam`'s two one-value anonymous enums `PED_MAX_ZOOM_IN = -1` and `PED_MAX_ZOOM_OUT = 1` (Camera.h:170,
  171 in the DWARF), used by `ClearPlayerWeaponMode`'s `MinZoom`/`MaxZoom`. cuenums: 64 of 65 enums the same; only
  `SCRIPT_ZOOM_*` is left, used as case labels only.
- `RotCamIfInFrontCar`'s `GotToRotateAndIsSafe` moved to function scope before the `if` (dwcmp `--scopes` clean).

## Learned

- **An unscoped enum without negative values still promotes to `int`**: `camId -= MOVIECAM20` is a signed
  subtraction and changes arm64's `IsTimeToExitThisDWCineyCamMode` (armv7 doesn't change), so the original's
  unsigned `20u` there isn't the enumerator. Check arm64 for every enum spelling in arithmetic.
- Several `--scopes` hints in this unit have the same shape: the original lists a block's locals at function scope
  (declaration lines inside what is a braced `if`/`else` in ours). Moving the declarations up fixed
  `RotCamIfInFrontCar`; in `Process_DW_HeliChaseCam` both a `continue` and declarations before the `if` change armv7's
  code.

## Next

- #1590: the remaining dwcmp and `--scopes` items are listed in the PR; all are hints or need a decompile-level
  shape.
