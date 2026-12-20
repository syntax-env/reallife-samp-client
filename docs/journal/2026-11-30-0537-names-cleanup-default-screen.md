# 2026-11-30: #2815 cleanup: DEFAULT_SCREEN_WIDTH/HEIGHT outside FrontEnd's widgets

**Done** (the cross-directory part of #2815): Frontend.h's `DEFAULT_SCREEN_WIDTH`/`DEFAULT_SCREEN_HEIGHT` (640.0f,
448.0f, #2834) where units scale between the 640 by 448 layout and the real screen: `RsGlobal.screenWidth /
640.0f` and `screenHeight / 448.0f` in garages, script4/6/10-13, Camera, Main, PlayerPed, AERadioTrackManager,
PostEffects, font, specialfx and sprite2d; the inverse scales and the layout's edges in MobileMenuMap, TapEffect,
hud, Radar, Frontend.cpp and Sprite.cpp's aspect ratio. Ten of them didn't include Frontend.h and now do.

Left as numbers: a layout width given as `* 640.0f` after the scale (WidgetPlayerInfo's convention from #2854),
`CFont::SetWrapx(640.0f)` and `ScriptTextCentreSize = 640.0f`, MobileMenuMap's `+ 640.0f` zoom margin.

**Learned:** including Frontend.h in script11.cpp puts `RwTextureAddressMode` in its DWARF, as in the original's
compile unit (its one "only in the original" goes away); no unit gained an "only in ours".

**Checks:** `make` and `make ARCH=arm64` identical; `tools/cuenums.py --brief` over the 21 changed objects shows no
new "only in ours" (script11's `AnimationId` was there before); `tools/format.sh --check` clean.
