# 2026-12-04: screen and HUD scaling through the shared helpers (#2909)

**Done:** the second shared-helper part adds the scaling section to `Core/dma.h`, the same as PC's. It renames
DEFAULT_SCREEN_WIDTH/HEIGHT, which meant the HUD's 640 x 448, to DEFAULT_HUD_WIDTH/HEIGHT at every use. The report's
DEFAULT_SCREEN_WIDTH/HEIGHT are 640 x 480: RsInitialize's window, skeleton.cpp's old RS_DEFAULT_SCREEN_*. Also:
- `screenWidth / 640.0f * size` becomes SCALE_HUD_X(size), `(size) * (screenWidth / 640.0f)` (190 sites). clang gives
  the same code for both operand orders, on armv7 and arm64. That's the order PC's cl needs.
- PostEffects.cpp's and hud.cpp's local SCREEN_SCALE_X/Y go.
- The other bare ratios are HUD_MULT_X/Y (163 sites).
- Offsets from the right, the bottom and the middle are HUD_RIGHT_X, HUD_BOTTOM_Y and HUD_CENTER_Y (8, 6 and 5).
- `(float)RsGlobal.screenWidth/Height` is SCREEN_WIDTH/HEIGHT. MobileMenu.cpp's local copy goes.
- CameraSize's 0.7 and 4/3 and CDraw's 4/3 are DEFAULT_VIEWWINDOW and DEFAULT_ASPECTRATIO.

Both builds are identical.

**Left written out:** AdjustableHUD.cpp's own SCREEN_SCALE_X (the touch layout's narrower wide-screen width) and
SCREEN_SCALE_SIZE. Its SCREEN_SCALE_Y is now plain HUD_MULT_Y. Also 13 lines whose operators around the
expression would regroup it inside a helper.
