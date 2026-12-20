# Camera and TaskPlayer HID names (#1590, #1645)

**Done**: Camera.cpp's literal touch-widget and HID casts are now the DWARF's names: `(CTouchInterface::WidgetIDs)175`
and `167` as `WIDGET_LOOK`/`WIDGET_PED_MOVE`, and `(HIDMapping)28..31` as `HID_MAPPING_LOOK_X/Y` and
`HID_MAPPING_PED_MOVE_X/Y`. TaskPlayer.cpp's `(HIDMapping)36` is now `HID_MAPPING_ENTER_AND_EXIT_TARGETING`.

**Learned**: the look widget is checked with the look axes and the ped-move widget with the move axes, which fits the
names. Both enums were already in HID.h and TouchInterface.h, so only the casts needed replacing.

**Next**: the rest of both units is in zsrv's open #2203 and #2201.
