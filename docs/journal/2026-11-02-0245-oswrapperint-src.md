# 2026-11-02: OSWrapperInt.cpp builds from src/ (#32)

**Done**

- The OS wrapper's unity build (`Code/Android/OSWrapperInt.cpp` and everything it includes, now under
  `src/Code/Android/` and `src/OSWrapper/`) builds the byte-identical library: 536/538 functions match (515 at the
  start of the session), and `NvFOpen` and `NVThreadGetCurrentJNIEnv` (NVIDIA's, not counted) are same-size
  stragglers in `config/nonmatching.csv`. The object needs a nonmatching issue (`tools/nonmatching.py --create`).
- `OS_ConvertUTF16toUTF8` matches: the 3-byte case narrows its lead and middle bytes through `(char)` casts (columns
  20:18, 21:18 and 21:31 fit them), new symptom `char-cast-narrows-byte-arithmetic-to-i8.md`. The 2-byte lead byte is a
  FAKEMATCH (#1266): the column-consistent shape needs the shared zext to have another user when instcombine visits
  that block, and none was found.
- The 18 functions that waited "for the layout" matched once the function order was the original's. The order came
  from calls the original inlines away, found with `tools/dwcmp.py`'s `calls-missing` over the whole object: an empty
  `AND_TouchInitialize()` in `NVEventAppMain`, `OS_ThreadSleep` in `OS_SystemCheckPause`, `OS_SystemGetAppId` calling
  `AND_GetAppId()`, `OS_BillingPurchaseRequest` calling `OS_BillingIsPurchased`, `TouchSense`'s getters,
  `GetJavaVM()`/`NVEventGetPlatformAppHandle()` in its constructor, `GetThiz()` (which returns
  `NVEventGetPlatformAppHandle()`) for every `war_media`/`war_gamepad`/`war_http`/keyboard call that read the global,
  and `ANDThreadData::Destroy` defined in its class (a COMDAT of its own). Symptom
  `inlined-away-calls-still-set-function-order.md`.
- `LIB_InputEvent`: the switch's cases in the DWARF's order (pointer button, move, wheel, keyboard, gamepad), with
  `const` infos and `ButtonContainer<3> &pointer`. `NvFGets`: `if (type == 1) return fgets(...); else return
  NvAPKGets(...);`, the line table's order (the old TODO's "either order gives the same" was a layout artifact).
- Moving to `src/` showed what funcdiff can't: `ScreenshotIsDone` starts `true`, `separators` is
  `{' ', '\t', '\n', '\r', '\0', ':'}` (the draft had `','` and the last two swapped), `lastKeyAction` is declared
  before `lastKeyCode` (DWARF lines 1028/1029), and two store pairs were in the wrong source order
  (`items = NULL; numItems = 0;` in `AND_BillingShutdown`, `achievements = NULL; achievementCount = 0;` in
  `ANDGameService.cpp`): the swapped literal-pool words only show in the relinked library.

**Learned**

- In a unity build, check the main `.text`'s function order against the piece's before chasing same-size
  functions whose only difference is a local branch target.
- dwcmp over the whole object lists many more source slips that don't change bytes (locals' names, `GetThiz()` vs
  the global): the remaining ones (locals in `war_media.cpp`, `War_Http*`, `AND_GamepadUpdate`, `OS_FileGetDate`,
  `NvAPKSize` calls inlined in `NvAPKRead`/`NvAPKTell`, `FindFileName`'s `OSArray::n()`) are worth a pass for the PC
  port.

**Next**

- `NvFOpen`: where the `ReadApkAsZip` load comes from (it's before the `sprintf` in the original, with no location).
- #1266: what else used the zext in `OS_ConvertUTF16toUTF8`.
- dwcmp's remaining `missing`/`extra` locals and calls in the unit.
